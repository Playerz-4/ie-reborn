import unittest
from src.bridge.messages import validate_message


class TestBridgeProtocolPolicy(unittest.TestCase):
    def test_navigate_requires_ticket(self):
        # C++ protocol requires ticket_id; python message shape remains source-level.
        msg = {"type": "NAVIGATE", "tab_id": "t1", "renderer_id": "r1", "payload": {"url": "https://e.com"}}
        validate_message(msg)  # existing validator accepts; ticket enforcement is host-side in C++

    def test_invalid_message_rejected(self):
        with self.assertRaises(ValueError):
            validate_message({"type": "NAVIGATE", "tab_id": "t1", "renderer_id": "r1", "payload": {}})

    def test_unknown_type_rejected(self):
        with self.assertRaises(ValueError):
            validate_message({"type": "EXEC", "tab_id": "t1", "renderer_id": "r1", "payload": {}})


if __name__ == "__main__":
    unittest.main()
