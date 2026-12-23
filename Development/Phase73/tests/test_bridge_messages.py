import unittest, sys, os
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'src'))
from bridge.messages import validate_message

class BridgeMessageTests(unittest.TestCase):
    def test_navigate_valid(self):
        m = validate_message({'type':'NAVIGATE','tab_id':'t1','renderer_id':'r1','payload':{'url':'https://example.com'}})
        self.assertEqual(m.type, 'NAVIGATE')

    def test_reject_unknown_type(self):
        with self.assertRaises(ValueError):
            validate_message({'type':'HACK','tab_id':'t1','renderer_id':'r1','payload':{}})

    def test_reject_missing_tab(self):
        with self.assertRaises(ValueError):
            validate_message({'type':'BACK','tab_id':'','renderer_id':'r1','payload':{}})

    def test_reject_navigate_missing_url(self):
        with self.assertRaises(ValueError):
            validate_message({'type':'NAVIGATE','tab_id':'t1','renderer_id':'r1','payload':{}})

    def test_title_changed_requires_title(self):
        with self.assertRaises(ValueError):
            validate_message({'type':'TITLE_CHANGED','tab_id':'t1','renderer_id':'r1','payload':{}})
        m = validate_message({'type':'TITLE_CHANGED','tab_id':'t1','renderer_id':'r1','payload':{'title':'Hi'}})
        self.assertEqual(m.payload['title'], 'Hi')

if __name__ == '__main__':
    unittest.main()
