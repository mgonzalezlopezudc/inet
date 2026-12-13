// SPDX-License-Identifier: LGPL-3.0-or-later

#include <charconv>
#include <memory>
#include <string_view>

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>

#include "inet/applications/dtn/IBundleSecurity.h"

namespace inet::dtn {

/**
 * @ingroup maritime_dtn
 *
 * Implements the configured local and peer protection context used by the bundle agent.
 */
class BundleSecurity : public cSimpleModule, public IBundleSecurity
{
  private:
    std::string localNode, peerNode;
    bool confidentiality = false;
    bool primaryIntegrity = false;
    uint32_t noncePrefix = 0;
    uint64_t counter = 0;
    std::vector<uint8_t> key;

  protected:
    void initialize() override;

  public:
    ~BundleSecurity() override { if (!key.empty()) OPENSSL_cleanse(key.data(), key.size()); }
    const std::string& getLocalNode() const override { return localNode; }
    const std::string& getPeerNode() const override { return peerNode; }
    bool encryptsPayload() const override { return confidentiality; }
    bool protectsPrimary() const override { return primaryIntegrity; }
    std::vector<uint8_t> sign(const std::vector<uint8_t>& input) const override;
    bool verify(const std::vector<uint8_t>& input, const std::vector<uint8_t>& signature) const override;
    std::vector<uint8_t> nextIv() override;
    std::vector<uint8_t> encrypt(const std::vector<uint8_t>& input, const std::vector<uint8_t>& aad,
                                  const std::vector<uint8_t>& iv, std::vector<uint8_t>& tag) const override;
    std::optional<std::vector<uint8_t>> decrypt(const std::vector<uint8_t>& input, const std::vector<uint8_t>& aad,
                                                 const std::vector<uint8_t>& iv, const std::vector<uint8_t>& tag) const override;
};

Define_Module(BundleSecurity);

void BundleSecurity::initialize()
{
    const auto local = BundleEncoding::normalizeAdministrativeEndpoint(par("localNode").stringValue());
    const auto peer = BundleEncoding::normalizeAdministrativeEndpoint(par("peerNode").stringValue());
    const auto mode = par("mode").stdstringValue();
    confidentiality = mode == "confidentiality";
    primaryIntegrity = mode == "primaryAndPayloadIntegrity";
    const auto prefix = par("noncePrefix").intValue();
    const std::string_view hex = par("keyHex").stringValue();
    if (!local || !peer || local == peer || hex.size() != (confidentiality ? 32 : 96) ||
        (confidentiality && (prefix < 1 || prefix > UINT32_MAX)))
        throw cRuntimeError("Invalid bundle security configuration");
    localNode = *local;
    peerNode = *peer;
    noncePrefix = confidentiality ? prefix : 0;
    for (size_t i = 0; i < hex.size(); i += 2) {
        unsigned value = 0;
        const auto result = std::from_chars(hex.data() + i, hex.data() + i + 2, value, 16);
        if (result.ec != std::errc{} || result.ptr != hex.data() + i + 2)
            throw cRuntimeError("Invalid hexadecimal bundle security key");
        key.push_back(value);
    }
}

std::vector<uint8_t> BundleSecurity::sign(const std::vector<uint8_t>& input) const
{
    std::vector<uint8_t> signature(48);
    unsigned length = 0;
    if (!HMAC(EVP_sha384(), key.data(), key.size(), input.data(), input.size(), signature.data(), &length) ||
        length != signature.size())
        throw cRuntimeError("Cannot compute bundle HMAC");
    return signature;
}

bool BundleSecurity::verify(const std::vector<uint8_t>& input, const std::vector<uint8_t>& signature) const
{
    const auto expected = sign(input);
    return signature.size() == expected.size() && CRYPTO_memcmp(signature.data(), expected.data(), expected.size()) == 0;
}

std::vector<uint8_t> BundleSecurity::nextIv()
{
    if (counter == UINT64_MAX)
        throw cRuntimeError("Bundle security nonce space exhausted");
    std::vector<uint8_t> iv(12);
    for (size_t i = 0; i < 4; ++i)
        iv[i] = noncePrefix >> (24 - 8 * i);
    for (size_t i = 0; i < 8; ++i)
        iv[4 + i] = counter >> (56 - 8 * i);
    ++counter;
    return iv;
}

std::vector<uint8_t> BundleSecurity::encrypt(const std::vector<uint8_t>& input, const std::vector<uint8_t>& aad,
                                              const std::vector<uint8_t>& iv, std::vector<uint8_t>& tag) const
{
    std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)> context(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
    std::vector<uint8_t> output(input.size() + EVP_MAX_BLOCK_LENGTH);
    tag.resize(16);
    int count = 0;
    int final = 0;
    if (!context || iv.size() != 12 ||
        !EVP_EncryptInit_ex(context.get(), EVP_aes_128_gcm(), nullptr, key.data(), iv.data()) ||
        !EVP_EncryptUpdate(context.get(), nullptr, &count, aad.data(), aad.size()) ||
        !EVP_EncryptUpdate(context.get(), output.data(), &count, input.data(), input.size()) ||
        !EVP_EncryptFinal_ex(context.get(), output.data() + count, &final) ||
        !EVP_CIPHER_CTX_ctrl(context.get(), EVP_CTRL_GCM_GET_TAG, tag.size(), tag.data()))
        throw cRuntimeError("Cannot encrypt bundle payload");
    output.resize(count + final);
    return output;
}

std::optional<std::vector<uint8_t>> BundleSecurity::decrypt(const std::vector<uint8_t>& input, const std::vector<uint8_t>& aad,
                                                            const std::vector<uint8_t>& iv, const std::vector<uint8_t>& tag) const
{
    std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)> context(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
    std::vector<uint8_t> output(input.size() + EVP_MAX_BLOCK_LENGTH);
    auto expected = tag;
    int count = 0;
    int final = 0;
    if (!context || iv.size() != 12 || tag.size() != 16 ||
        !EVP_DecryptInit_ex(context.get(), EVP_aes_128_gcm(), nullptr, key.data(), iv.data()) ||
        !EVP_DecryptUpdate(context.get(), nullptr, &count, aad.data(), aad.size()) ||
        !EVP_DecryptUpdate(context.get(), output.data(), &count, input.data(), input.size()) ||
        !EVP_CIPHER_CTX_ctrl(context.get(), EVP_CTRL_GCM_SET_TAG, expected.size(), expected.data()) ||
        !EVP_DecryptFinal_ex(context.get(), output.data() + count, &final)) {
        OPENSSL_cleanse(output.data(), output.size());
        return std::nullopt;
    }
    output.resize(count + final);
    return output;
}

} // namespace inet::dtn
