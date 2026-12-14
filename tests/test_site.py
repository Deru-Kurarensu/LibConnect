from pathlib import Path
import unittest
from html.parser import HTMLParser
ROOT = Path(__file__).resolve().parents[1] / 'site'
class Links(HTMLParser):
    def __init__(self): super().__init__(); self.links=[]
    def handle_starttag(self, tag, attrs):
        for k,v in attrs:
            if k in ('href','src') and v: self.links.append(v)
class SiteTests(unittest.TestCase):
    def test_pages(self):
        for page in ('index.html','dashboard/index.html','sign-in/index.html'):
            html=(ROOT/page).read_text(); self.assertIn('Marikina Polytechnic College',html); self.assertIn('viewport',html)
    def test_services(self):
        for page in ('index.html','dashboard/index.html'):
            html=(ROOT/page).read_text()
            for label in ('Laptop borrowing','Desktop PC usage','Content Creation Laboratory'): self.assertIn(label,html)
    def test_no_fake_availability(self):
        self.assertIn('Availability not connected',(ROOT/'dashboard/index.html').read_text())
        self.assertNotIn('type="password"',(ROOT/'sign-in/index.html').read_text())
    def test_internal_links(self):
        for page in ROOT.rglob('*.html'):
            p=Links(); p.feed(page.read_text())
            for href in p.links:
                if href.startswith('/') and not href.startswith('//'):
                    path=ROOT/href.split('#')[0].lstrip('/')
                    if path.is_dir(): path=path/'index.html'
                    self.assertTrue(path.exists(),href)
if __name__=='__main__': unittest.main()
