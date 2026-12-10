import ssl
import unittest
from pathlib import Path


class CaHeaderTest(unittest.TestCase):
    def test_header_contains_the_trusted_lets_encrypt_roots(self):
        path = Path(__file__).resolve().parents[1] / "my-esp-libraries/CommonTLS/CommonTLSRoots.h"
        header = path.read_text(encoding="ascii")
        pem = header.split('R"PEM(', 1)[1].split(')PEM"', 1)[0]

        context = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
        context.load_verify_locations(cadata=pem)
        names = {value for root in context.get_ca_certs()
                 for entry in root["subject"] for key, value in entry if key == "commonName"}
        self.assertTrue({"ISRG Root X1", "ISRG Root X2", "Root YE", "Root YR"}.issubset(names))
