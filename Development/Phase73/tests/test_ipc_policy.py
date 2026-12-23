import unittest
import time

from src.bridge.ipc_policy import PipeIdentity, build_pipe_name, validate_identity, validate_navigation_request, TimeoutGuard


class TestIpcPolicy(unittest.TestCase):
    def test_pipe_name_scoped(self):
        name = build_pipe_name(r"\\.\pipe", "S-1-5-21", "sess1", "tab 1")
        self.assertIn("reborn-", name)
        self.assertIn("sess1", name)
        self.assertNotIn(" ", name)

    def test_identity_match(self):
        a = PipeIdentity("u1", "s1", "t1", "r1", 123)
        validate_identity(a, PipeIdentity("u1", "s1", "t1", "r1", 123))

    def test_identity_mismatch(self):
        a = PipeIdentity("u1", "s1", "t1", "r1", 123)
        with self.assertRaises(ValueError):
            validate_identity(a, PipeIdentity("u2", "s1", "t1", "r1", 123))
        with self.assertRaises(ValueError):
            validate_identity(a, PipeIdentity("u1", "s1", "t1", "r1", 999))

    def test_ticket_validation(self):
        t = {"used": False, "expires_at": time.time() + 30, "tab_id": "t1", "renderer_id": "r1", "url": "https://e.com"}
        validate_navigation_request(t, tab_id="t1", renderer_id="r1", url="https://e.com")

    def test_ticket_replay_rejected(self):
        t = {"used": True, "expires_at": time.time() + 30, "tab_id": "t1", "renderer_id": "r1", "url": "https://e.com"}
        with self.assertRaises(ValueError):
            validate_navigation_request(t, tab_id="t1", renderer_id="r1", url="https://e.com")

    def test_ticket_expired_rejected(self):
        t = {"used": False, "expires_at": time.time() - 1, "tab_id": "t1", "renderer_id": "r1", "url": "https://e.com"}
        with self.assertRaises(ValueError):
            validate_navigation_request(t, tab_id="t1", renderer_id="r1", url="https://e.com")

    def test_ticket_mismatch_rejected(self):
        t = {"used": False, "expires_at": time.time() + 30, "tab_id": "t1", "renderer_id": "r1", "url": "https://e.com"}
        with self.assertRaises(ValueError):
            validate_navigation_request(t, tab_id="t2", renderer_id="r1", url="https://e.com")

    def test_timeout_guard(self):
        g = TimeoutGuard(5)
        self.assertFalse(g.timed_out(started_at=100, now=104))
        self.assertTrue(g.timed_out(started_at=100, now=105))


if __name__ == "__main__":
    unittest.main()
