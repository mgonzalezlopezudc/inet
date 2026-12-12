# SPDX-License-Identifier: LGPL-3.0-or-later

"""Run native TCPCLv4 TLS controls with temporary PKIX credentials."""

import argparse
import shlex
import subprocess
import tempfile
from pathlib import Path


ROOT = Path(__file__).resolve().parents[5]
FIXTURE = ROOT / "tests/protocol/dtn/BundleTcpSession.test"
OID = "1.3.6.1.5.5.7"
ACTIVE = "BundleTcpSessionFixture.sensor.app[0].cla"
PASSIVE = "BundleTcpSessionFixture.receiver.app[0].cla"
AGENT = "BundleTcpSessionFixture.receiver.app[0].agent"


def openssl(*args, work):
    subprocess.run(["openssl", *args], cwd=work, stdout=subprocess.DEVNULL, check=True)


def create_ca(name, work):
    openssl("req", "-new", "-x509", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:prime256v1",
            "-noenc", "-days", "1", "-subj", f"/CN={name}", "-addext", "basicConstraints=critical,CA:TRUE",
            "-addext", "keyUsage=critical,keyCertSign,cRLSign", "-keyout", f"{name}.key",
            "-out", f"{name}.pem", work=work)


def issue(name, node, work, bundle_security=True):
    openssl("req", "-new", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:prime256v1",
            "-noenc", "-subj", f"/CN={name}", "-keyout", f"{name}.key", "-out", f"{name}.csr", work=work)
    purposes = f"serverAuth,clientAuth,{OID}.3.35" if bundle_security else "serverAuth,clientAuth"
    extensions = work / f"{name}.ext"
    extensions.write_text(
        "basicConstraints=critical,CA:FALSE\nkeyUsage=critical,digitalSignature\n"
        f"extendedKeyUsage={purposes}\nsubjectAltName=otherName:{OID}.8.11;IA5:{node}\n",
        encoding="utf-8",
    )
    openssl("x509", "-req", "-days", "1", "-in", f"{name}.csr", "-CA", "test-ca.pem",
            "-CAkey", "test-ca.key", "-CAcreateserial", "-extfile", extensions.name,
            "-out", f"{name}.pem", work=work)


def read_scalars(path):
    values = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        if line.startswith("scalar "):
            _, module, name, value = shlex.split(line)
            values[module, name] = float(value)
    return values


def run_case(work, fixture, mode, name, source="source", sink="sink", source_ca="test-ca",
             active_tls=True, passive_tls=True, succeed=False, alternate_node=False):
    scalar_path = work / f"{name}.sca"
    ini = work / f"{name}.ini"
    overrides = [
        "[Config TlsControl]", f'output-scalar-file = "{scalar_path}"',
        "record-eventlog = false", "**.vector-recording = false",
    ]
    for host, enabled, certificate, ca in (("sensor", active_tls, source, source_ca),
                                           ("receiver", passive_tls, sink, "test-ca")):
        module = f"*.{host}.app[0].cla"
        overrides.extend((
            f"{module}.requireTls = {str(enabled).lower()}",
            f'{module}.tlsCaFile = "{work / (ca + ".pem")}"',
            f'{module}.tlsCertificateFile = "{work / (certificate + ".pem")}"',
            f'{module}.tlsKeyFile = "{work / (certificate + ".key")}"',
        ))
    if alternate_node:
        overrides.extend(('*.receiver.app[0].sourceEid = "dtn://other/"', '*.receiver.app[0].endpoint.role = "idle"'))
    ini.write_text("\n".join(overrides) + "\n", encoding="utf-8")
    suffix = "_dbg" if mode == "debug" else ""
    command = [f"opp_run{suffix}", "-u", "Cmdenv", "-n", f"{fixture}:{ROOT / 'src'}",
               "-l", str(ROOT / "src" / "INET"), "-f", str(fixture / "omnetpp.ini"),
               "-f", str(ini), "-c", "TlsControl", "-r", "1", "--cmdenv-express-mode=true"]
    result = subprocess.run(command, cwd=work, text=True, capture_output=True)
    if result.returncode:
        raise RuntimeError(f"{name} failed to run\n{result.stdout}\n{result.stderr}")
    scalars = read_scalars(scalar_path)
    assert scalars[AGENT, "delivered"] == succeed, name
    assert scalars[ACTIVE, "acknowledged"] == succeed, name
    if succeed:
        assert scalars[ACTIVE, "tlsHandshakes"] == scalars[PASSIVE, "tlsHandshakes"] == 1, name
        assert scalars[ACTIVE, "terminated"] == scalars[PASSIVE, "terminated"] == 1, name
        assert scalars[PASSIVE, "receivedSegments"] == 4, name
    else:
        assert scalars[ACTIVE, "started"] == 0 and scalars[PASSIVE, "started"] == alternate_node, name
        assert scalars[ACTIVE, "failed"] + scalars[PASSIVE, "failed"] >= 1, name
        if alternate_node:
            assert scalars[ACTIVE, "tlsHandshakes"] == scalars[PASSIVE, "tlsHandshakes"] == 1, name
    print(f"{mode}: {name} passed", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=("debug", "release"), required=True)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="inet-tcpcl-tls-") as directory:
        work = Path(directory)
        subprocess.run(["opp_test", "gen", "-w", str(work), str(FIXTURE)], check=True)
        fixture = work / FIXTURE.stem
        create_ca("test-ca", work)
        create_ca("untrusted-ca", work)
        issue("source", "dtn://sensor/", work)
        issue("sink", "dtn://sink/", work)
        issue("wrong-node", "dtn://unrelated/", work)
        issue("wrong-purpose", "dtn://sink/", work, bundle_security=False)
        def run(name, **options):
            run_case(work, fixture, args.mode, name, **options)

        run("mutual-tls", succeed=True)
        run("wrong-server-node", sink="wrong-node")
        run("wrong-client-node", source="wrong-node")
        run("untrusted-server", source_ca="untrusted-ca")
        run("wrong-extended-purpose", sink="wrong-purpose")
        run("cleartext-passive", passive_tls=False)
        run("cleartext-active", active_tls=False)
        run("wrong-session-node", alternate_node=True)


if __name__ == "__main__":
    main()
