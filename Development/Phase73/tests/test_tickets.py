import unittest, time, sys, os
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'src'))
from tickets.tickets import TicketStore

class TicketTests(unittest.TestCase):
    def test_issue_and_consume(self):
        s = TicketStore(ttl_seconds=30)
        t = s.issue('tab1', 'r1', 'https://example.com')
        c = s.consume(t.ticket_id, 'tab1', 'r1', 'https://example.com')
        self.assertEqual(c.ticket_id, t.ticket_id)

    def test_single_use_replay_rejected(self):
        s = TicketStore()
        t = s.issue('tab1', 'r1', 'https://example.com')
        s.consume(t.ticket_id, 'tab1', 'r1', 'https://example.com')
        with self.assertRaises(ValueError):
            s.consume(t.ticket_id, 'tab1', 'r1', 'https://example.com')

    def test_cross_tab_mismatch_rejected(self):
        s = TicketStore()
        t = s.issue('tab1', 'r1', 'https://example.com')
        with self.assertRaises(ValueError):
            s.consume(t.ticket_id, 'tab2', 'r1', 'https://example.com')

    def test_wrong_url_rejected(self):
        s = TicketStore()
        t = s.issue('tab1', 'r1', 'https://example.com')
        with self.assertRaises(ValueError):
            s.consume(t.ticket_id, 'tab1', 'r1', 'https://evil.example')

    def test_expired_rejected(self):
        s = TicketStore(ttl_seconds=0)
        t = s.issue('tab1', 'r1', 'https://example.com')
        time.sleep(0.01)
        with self.assertRaises(ValueError):
            s.consume(t.ticket_id, 'tab1', 'r1', 'https://example.com')

    def test_unknown_rejected(self):
        s = TicketStore()
        with self.assertRaises(KeyError):
            s.consume('nope', 'tab1', 'r1', 'https://example.com')

if __name__ == '__main__':
    unittest.main()
