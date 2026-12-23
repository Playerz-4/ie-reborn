import unittest
import sys, os
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'src'))
from navigation.router import NavigationRouter

class RouterTests(unittest.TestCase):
    def setUp(self):
        self.r = NavigationRouter()

    def test_search_query(self):
        res = self.r.classify('Minecraft')
        self.assertEqual(res.action, 'search')
        self.assertEqual(res.url, 'https://www.bing.com/search?q=Minecraft')

    def test_search_query_spaces(self):
        res = self.r.classify('Windows 7')
        self.assertEqual(res.action, 'search')
        self.assertEqual(res.url, 'https://www.bing.com/search?q=Windows+7')

    def test_direct_url(self):
        res = self.r.classify('https://youtube.com')
        self.assertEqual(res.action, 'navigate')
        self.assertEqual(res.url, 'https://youtube.com')

    def test_domain_normalized(self):
        res = self.r.classify('example.com')
        self.assertEqual(res.action, 'navigate')
        self.assertEqual(res.url, 'https://example.com')

    def test_duplicate_per_tab(self):
        a = self.r.route_for_tab('tab1', 'https://example.com')
        b = self.r.route_for_tab('tab1', 'https://example.com')
        self.assertEqual(a.action, 'navigate')
        self.assertEqual(b.reason, 'duplicate')

    def test_different_tabs_independent(self):
        a = self.r.route_for_tab('tab1', 'https://example.com')
        b = self.r.route_for_tab('tab2', 'https://example.com')
        self.assertEqual(a.action, 'navigate')
        self.assertEqual(b.action, 'navigate')

    def test_ignore_about_blank(self):
        res = self.r.classify('about:blank')
        self.assertEqual(res.action, 'ignore')

    def test_ignore_javascript(self):
        res = self.r.classify('javascript:void(0)')
        self.assertEqual(res.action, 'ignore')

if __name__ == '__main__':
    unittest.main()
