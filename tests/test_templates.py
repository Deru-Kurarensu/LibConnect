"""Render new Jinja templates in the local Jinja runtime, without Flask."""
import unittest
from pathlib import Path
from library import Library,blank_state,KINDS
from dsa import benchmark
from test_library import ADMIN,ASSIST,student
try:
 from jinja2 import Environment,FileSystemLoader,select_autoescape
except ImportError: Environment=None
@unittest.skipUnless(Environment,'Jinja2 unavailable')
class TemplateTests(unittest.TestCase):
 def setUp(self):
  self.lib=Library(blank_state());self.lib.act(ADMIN,'add',{'id':'L1','name':'<script>bad</script>','kind':'laptop'});self.lib.act(student('a'),'request',{'kind':'laptop'});self.env=Environment(loader=FileSystemLoader(str(Path(__file__).resolve().parents[1]/'templates')),autoescape=select_autoescape());self.env.globals.update(csrf_token=lambda:'sample-csrf',url_for=lambda endpoint,role=None:f'/{endpoint}/{role or ""}',get_flashed_messages=lambda **kw:[])
 def render(self,page,p):return self.env.get_template(page).render(profile=p|{'full_name':'Test'},role=p['role'],title=p['role'],data=self.lib.view(p),kinds=KINDS,results=benchmark(31))
 def test_admin_and_student_render(self):
  html=self.render('operations.html',ADMIN);self.assertIn('Retire resource',html);self.assertIn('&lt;script&gt;',html);self.assertNotIn('<script>bad</script>',html)
  html=self.render('operations.html',student('a'));self.assertIn('Join waiting queue',html);self.assertNotIn('Retire resource',html);self.assertNotIn('Allocate / release',html)
 def test_assistant_and_dsa(self):
  html=self.render('operations.html',ASSIST);self.assertIn('Allocate / release',html);self.assertNotIn('Retire resource',html)
  html=self.render('dsa.html',ADMIN);self.assertIn('Skewed BST comparisons',html);self.assertIn('Actual BST links',html)
