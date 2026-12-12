# SPDX-License-Identifier: LGPL-3.0-or-later

"""Exercise production INET TCPCLv4 against an independent Python TLS wire peer."""

import argparse
import socket
import ssl
import struct
import subprocess
import tempfile
import time
from pathlib import Path

from cryptography import x509

from verify_tcpcl_framing import append_crc32c, session_init
from verify_tcpcl_tls import OID, ROOT, create_ca, issue, read_scalars


FIXTURE = Path(__file__).with_name("tcpcl-tls-relay.test")
CLA = "InteropFixture.node.app[0].cla"
ENDPOINT = "InteropFixture.node.app[0].endpoint"
CONTACT = b"dtn!\x04\x01"
TERMINATE = b"\x05\x00\x00"
TERMINATE_REPLY = b"\x05\x01\x00"
SEGMENT_MRU = 32
TRANSFER_MRU = 4096


def exact(socket, length):
    data = bytearray()
    while len(data) < length:
        received = socket.recv(length - len(data))
        if not received:
            raise EOFError(f"TCPCL peer closed after {len(data)} of {length} bytes")
        data.extend(received)
    return bytes(data)


def verify_node(connection, node):
    certificate = x509.load_der_x509_certificate(connection.getpeercert(binary_form=True))
    names = certificate.extensions.get_extension_for_class(x509.SubjectAlternativeName).value
    expected = b"\x16" + bytes([len(node)]) + node
    assert any(name.type_id.dotted_string == f"{OID}.8.11" and name.value == expected
               for name in names.get_values_for_type(x509.OtherName)), node


def expected_bundle():
    # dtnTime 1100, sequence 0, 40 s lifetime, ipn:10.0 -> ipn:11.1.
    primary = bytes.fromhex("890704028202820b018202820a008201008219044c00199c40")
    payload = bytes.fromhex("86010100025820") + bytes(range(1, 33))
    return b"\x9f" + append_crc32c(primary) + append_crc32c(payload) + b"\xff"


def receive_init(connection, expected_node):
    kind, keepalive, segment_mru, transfer_mru, length = struct.unpack("!BHQQH", exact(connection, 21))
    assert (kind, keepalive, segment_mru) == (7, 0, SEGMENT_MRU)
    assert transfer_mru >= len(expected_bundle())
    assert exact(connection, length) == expected_node
    assert exact(connection, 4) == bytes(4)


def receive_bundle(connection):
    bundle = bytearray()
    while True:
        kind, flags, identifier = struct.unpack("!BBQ", exact(connection, 10))
        assert kind == 1 and identifier == 0
        if not bundle:
            assert flags == 2 and exact(connection, 4) == struct.pack("!I", 13)
            assert exact(connection, 13) == struct.pack("!BHHQ", 1, 1, 8, len(expected_bundle()))
        else:
            assert flags in (0, 1)
        length, = struct.unpack("!Q", exact(connection, 8))
        assert 0 < length <= SEGMENT_MRU
        bundle.extend(exact(connection, length))
        assert len(bundle) <= len(expected_bundle())
        connection.sendall(struct.pack("!BBQQ", 2, flags, identifier, len(bundle)))
        if flags == 1:
            assert bundle == expected_bundle()
            return


def send_bundle(connection):
    bundle = expected_bundle()
    for offset in range(0, len(bundle), SEGMENT_MRU):
        segment = bundle[offset:offset + SEGMENT_MRU]
        flags = (2 if offset == 0 else 0) | (1 if offset + len(segment) == len(bundle) else 0)
        header = struct.pack("!BBQ", 1, flags, 7)
        if flags & 2:
            header += struct.pack("!IBHHQ", 13, 1, 1, 8, len(bundle))
        connection.sendall(header + struct.pack("!Q", len(segment)) + segment)
        assert exact(connection, 18) == struct.pack("!BBQQ", 2, flags, 7, offset + len(segment))


def exchange(connection, inet_active, wrong_session):
    local_node = b"ipn:11.0" if inet_active else b"ipn:10.0"
    remote_node = b"ipn:10.0" if inet_active else b"ipn:11.0"
    assert connection.version() == "TLSv1.3"
    verify_node(connection, remote_node)
    if inet_active:
        receive_init(connection, remote_node)
    if wrong_session:
        connection.sendall(session_init(0, SEGMENT_MRU, TRANSFER_MRU, b"ipn:12.0"))
        assert exact(connection, 3) == b"\x05\x00\x04"
        connection.sendall(b"\x05\x01\x04")
        connection.unwrap().close()
        return
    init = session_init(0, SEGMENT_MRU, TRANSFER_MRU, local_node)
    connection.sendall(init)
    if inet_active:
        receive_bundle(connection)
        assert exact(connection, 3) == TERMINATE
        connection.sendall(TERMINATE_REPLY)
    else:
        receive_init(connection, remote_node)
        send_bundle(connection)
        connection.sendall(TERMINATE)
        assert exact(connection, 3) == TERMINATE_REPLY
    connection.unwrap().close()


def run_wire_peer(connection, context, inet_active, control):
    connection.settimeout(5)
    if not inet_active:
        connection.sendall(CONTACT)
    assert exact(connection, len(CONTACT)) == CONTACT
    if inet_active:
        connection.sendall(CONTACT)
    try:
        with context.wrap_socket(connection, server_side=inet_active) as secured:
            if control == "wrong-certificate":
                # The TLS 1.3 client may return from its handshake before the server alerts.
                assert secured.recv(1) == b"", "Unverified peer received TCPCL data"
            else:
                exchange(secured, inet_active, control == "wrong-session")
    except ssl.SSLError as error:
        if control != "wrong-certificate" or "ALERT" not in (error.reason or ""):
            raise


def build_relay(work, mode):
    subprocess.run(["opp_test", "gen", "-w", str(work), str(FIXTURE)], check=True)
    suffix = "_dbg" if mode == "debug" else ""
    subprocess.run(["opp_makemake", "-f", "--deep", "-u", "Cmdenv", "-o", "TcpclRelay",
                    f"-I{ROOT / 'src'}", f"-L{ROOT / 'src'}", f"-lINET{suffix}"], cwd=work, check=True)
    subprocess.run(["make", "-j4", f"MODE={mode}"], cwd=work, check=True)
    return work / f"TcpclRelay{suffix}"


def wait_for_port(process, path):
    deadline = time.monotonic() + 8
    while time.monotonic() < deadline and process.poll() is None:
        if path.exists() and (port := path.read_text().strip()):
            return int(port)
        time.sleep(0.01)
    raise RuntimeError("The simulation did not publish its loopback port")


def run_case(work, binary, fixture, inet_active, control):
    role = "Active" if inet_active else "Passive"
    directory = work / f"{role.lower()}-{control}"
    directory.mkdir()
    certificate = "wrong" if control == "wrong-certificate" else ("sink" if inet_active else "source")
    local_certificate = "source" if inet_active else "sink"
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER if inet_active else ssl.PROTOCOL_TLS_CLIENT)
    context.minimum_version = ssl.TLSVersion.TLSv1_3
    context.check_hostname = False
    context.verify_mode = ssl.CERT_REQUIRED
    context.load_verify_locations(work / "test-ca.pem")
    context.load_cert_chain(work / f"{certificate}.pem", work / f"{certificate}.key")
    with socket.socket() as listener, (directory / "simulation.log").open("w") as log:
        arguments = [str(binary), "-u", "Cmdenv", "-n", f"{fixture}:{ROOT / 'src'}",
                     "-f", str(fixture / "omnetpp.ini"), "-c", role, "--cmdenv-express-mode=true",
                     "--output-scalar-file=result.sca",
                     f'--*.node.app[0].cla.tlsCaFile="{work / "test-ca.pem"}"',
                     f'--*.node.app[0].cla.tlsCertificateFile="{work / (local_certificate + ".pem")}"',
                     f'--*.node.app[0].cla.tlsKeyFile="{work / (local_certificate + ".key")}"']
        if inet_active:
            listener.bind(("127.0.0.1", 0))
            listener.listen(1)
            listener.settimeout(8)
            arguments.append(f"--*.relay.app[0].port={listener.getsockname()[1]}")
        process = subprocess.Popen(arguments, cwd=directory, stdout=log, stderr=subprocess.STDOUT)
        try:
            if inet_active:
                connection, _ = listener.accept()
            else:
                port = wait_for_port(process, directory / "relay.port")
                connection = socket.create_connection(("127.0.0.1", port), timeout=5)
            with connection:
                run_wire_peer(connection, context, inet_active, control)
            assert process.wait(timeout=8) == 0
        except Exception as error:
            raise RuntimeError(f"{directory.name} failed\n{(directory / 'simulation.log').read_text()}") from error
        finally:
            if process.poll() is None:
                process.kill()
                process.wait()
    scalars = read_scalars(directory / "result.sca")
    succeeded = control == "matched"
    assert scalars[CLA, "failed"] == (not succeeded), directory.name
    assert scalars[CLA, "started"] == scalars[CLA, "terminated"] == succeeded, directory.name
    assert scalars[CLA, "tlsHandshakes"] == (control != "wrong-certificate"), directory.name
    assert scalars[CLA, "acknowledged"] == (inet_active and succeeded), directory.name
    assert scalars[CLA, "received"] == scalars[ENDPOINT, "delivered"] == (not inet_active and succeeded), directory.name
    print(f"{directory.name}: passed", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=("debug", "release"), required=True)
    parser.add_argument("--work-dir", type=Path, help="retain run artifacts in a new directory")
    args = parser.parse_args()

    def run(work):
        binary = build_relay(work, args.mode)
        fixture = work / FIXTURE.stem.replace("-", "_")
        create_ca("test-ca", work)
        issue("source", "ipn:10.0", work)
        issue("sink", "ipn:11.0", work)
        issue("wrong", "ipn:12.0", work)
        for inet_active in (True, False):
            for control in ("matched", "wrong-certificate", "wrong-session"):
                run_case(work, binary, fixture, inet_active, control)

    if args.work_dir:
        work = args.work_dir.resolve()
        work.mkdir(parents=True)
        try:
            run(work)
        finally:
            for key in work.glob("*.key"):
                key.unlink()
    else:
        with tempfile.TemporaryDirectory(prefix="inet-tcpcl-peer-") as directory:
            run(Path(directory))


if __name__ == "__main__":
    main()
