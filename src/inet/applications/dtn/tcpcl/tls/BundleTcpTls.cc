// SPDX-License-Identifier: LGPL-3.0-or-later

#include <array>
#include <string_view>

#include <openssl/err.h>
#include <openssl/ssl.h>
#include <openssl/x509v3.h>

#include "inet/applications/dtn/tcpcl/BundleTcpTls.h"

namespace inet::dtn {

namespace {

using AltNames = std::unique_ptr<GENERAL_NAMES, decltype(&GENERAL_NAMES_free)>;

bool permitsBundleSecurity(X509 *certificate)
{
    int status = -1;
    const std::unique_ptr<EXTENDED_KEY_USAGE, decltype(&EXTENDED_KEY_USAGE_free)> purposes(
        static_cast<EXTENDED_KEY_USAGE *>(X509_get_ext_d2i(certificate, NID_ext_key_usage, &status, nullptr)),
        EXTENDED_KEY_USAGE_free);
    if (!purposes)
        return status == -1; // No EKU extension.
    const std::unique_ptr<ASN1_OBJECT, decltype(&ASN1_OBJECT_free)> bundleSecurity(
        OBJ_txt2obj("1.3.6.1.5.5.7.3.35", 1), ASN1_OBJECT_free);
    for (int i = 0; bundleSecurity && i < sk_ASN1_OBJECT_num(purposes.get()); ++i)
        if (OBJ_cmp(sk_ASN1_OBJECT_value(purposes.get(), i), bundleSecurity.get()) == 0)
            return true;
    return false;
}

bool matchesNode(X509 *certificate, std::string_view node)
{
    AltNames names(static_cast<GENERAL_NAMES *>(X509_get_ext_d2i(certificate, NID_subject_alt_name, nullptr, nullptr)),
                   GENERAL_NAMES_free);
    if (!names)
        return false;
    const std::unique_ptr<ASN1_OBJECT, decltype(&ASN1_OBJECT_free)> bundleEid(OBJ_txt2obj("1.3.6.1.5.5.7.8.11", 1), ASN1_OBJECT_free);
    for (int i = 0; bundleEid && i < sk_GENERAL_NAME_num(names.get()); ++i) {
        const auto name = sk_GENERAL_NAME_value(names.get(), i);
        if (name->type != GEN_OTHERNAME || OBJ_cmp(name->d.otherName->type_id, bundleEid.get()) != 0)
            continue;
        const auto value = name->d.otherName->value;
        if (ASN1_TYPE_get(value) != V_ASN1_IA5STRING)
            continue;
        const auto text = value->value.ia5string;
        if (std::string_view(reinterpret_cast<const char *>(ASN1_STRING_get0_data(text)), ASN1_STRING_length(text)) == node)
            return true;
    }
    return false;
}

/**
 * @ingroup maritime_dtn
 *
 * Drives a TLS session using buffered input and output so the simulation controls transport timing.
 */
class OpenSslBundleTcpTls : public BundleTcpTls
{
  private:
    std::string peerNode;
    std::unique_ptr<SSL_CTX, decltype(&SSL_CTX_free)> context{SSL_CTX_new(TLS_method()), SSL_CTX_free};
    std::unique_ptr<SSL, decltype(&SSL_free)> session{nullptr, SSL_free};

    static int verifyPeer(int verified, X509_STORE_CTX *store)
    {
        if (!verified || X509_STORE_CTX_get_error_depth(store) != 0)
            return verified;
        auto ssl = static_cast<SSL *>(X509_STORE_CTX_get_ex_data(store, SSL_get_ex_data_X509_STORE_CTX_idx()));
        auto owner = static_cast<const OpenSslBundleTcpTls *>(SSL_get_app_data(ssl));
        const auto certificate = X509_STORE_CTX_get_current_cert(store);
        if (permitsBundleSecurity(certificate) && matchesNode(certificate, owner->peerNode))
            return 1;
        X509_STORE_CTX_set_error(store, X509_V_ERR_APPLICATION_VERIFICATION);
        return 0;
    }

  public:
    OpenSslBundleTcpTls(bool active, const std::string& peer, const char *ca, const char *certificate, const char *key) :
        peerNode(peer)
    {
        if (!context || !SSL_CTX_set_min_proto_version(context.get(), TLS1_3_VERSION) ||
            !SSL_CTX_load_verify_locations(context.get(), ca, nullptr) ||
            !SSL_CTX_use_certificate_chain_file(context.get(), certificate) ||
            !SSL_CTX_use_PrivateKey_file(context.get(), key, SSL_FILETYPE_PEM) ||
            !SSL_CTX_check_private_key(context.get()))
            throw cRuntimeError("Could not configure TCPCL TLS credentials");
        SSL_CTX_set_verify(context.get(), SSL_VERIFY_PEER | SSL_VERIFY_FAIL_IF_NO_PEER_CERT, verifyPeer);
        SSL_CTX_set_session_cache_mode(context.get(), SSL_SESS_CACHE_OFF);
        SSL_CTX_set_num_tickets(context.get(), 0);
        session.reset(SSL_new(context.get()));
        std::unique_ptr<BIO, decltype(&BIO_free)> input(BIO_new(BIO_s_mem()), BIO_free);
        std::unique_ptr<BIO, decltype(&BIO_free)> output(BIO_new(BIO_s_mem()), BIO_free);
        if (!session || !input || !output || !SSL_set_app_data(session.get(), this))
            throw cRuntimeError("Could not allocate TCPCL TLS session");
        SSL_set_bio(session.get(), input.release(), output.release());
        if (active)
            SSL_set_connect_state(session.get());
        else
            SSL_set_accept_state(session.get());
    }

    bool receive(const std::vector<uint8_t>& ciphertext, std::vector<uint8_t>& plaintext) override
    {
        if (!ciphertext.empty() &&
            BIO_write(SSL_get_rbio(session.get()), ciphertext.data(), ciphertext.size()) != static_cast<int>(ciphertext.size()))
            return false;
        if (!isEstablished()) {
            ERR_clear_error();
            const auto result = SSL_do_handshake(session.get());
            if (result != 1)
                return SSL_get_error(session.get(), result) == SSL_ERROR_WANT_READ;
        }
        std::array<uint8_t, 16384> buffer;
        while (true) {
            ERR_clear_error();
            const auto result = SSL_read(session.get(), buffer.data(), buffer.size());
            if (result <= 0) {
                const auto error = SSL_get_error(session.get(), result);
                return error == SSL_ERROR_WANT_READ || error == SSL_ERROR_ZERO_RETURN;
            }
            plaintext.insert(plaintext.end(), buffer.begin(), buffer.begin() + result);
        }
    }

    bool isEstablished() const override { return SSL_is_init_finished(session.get()); }

    bool write(const std::vector<uint8_t>& plaintext) override
    {
        ERR_clear_error();
        return SSL_write(session.get(), plaintext.data(), plaintext.size()) == static_cast<int>(plaintext.size());
    }

    void shutdown() override { SSL_shutdown(session.get()); }

    std::vector<uint8_t> takeOutput() override
    {
        auto output = SSL_get_wbio(session.get());
        std::vector<uint8_t> bytes(BIO_ctrl_pending(output));
        if (!bytes.empty() && BIO_read(output, bytes.data(), bytes.size()) != static_cast<int>(bytes.size()))
            throw cRuntimeError("Could not drain TCPCL TLS output");
        return bytes;
    }
};

} // namespace

std::unique_ptr<BundleTcpTls> createBundleTcpTls(bool active, const std::string& peerNode,
                                                const char *caFile, const char *certificateFile, const char *keyFile)
{
    return std::make_unique<OpenSslBundleTcpTls>(active, peerNode, caFile, certificateFile, keyFile);
}

} // namespace inet::dtn
