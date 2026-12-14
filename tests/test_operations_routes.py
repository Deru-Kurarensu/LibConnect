"""Run after installing Flask; no cloud project or real accounts needed."""
import unittest,tempfile,os
from test_routes import FakeGateway,create_app
from storage import SQLiteTestStore
@unittest.skipUnless(create_app,'Flask dependency unavailable')
class OperationsRouteTests(unittest.TestCase):
 def setUp(self):
  self.tmp=tempfile.TemporaryDirectory();self.addCleanup(self.tmp.cleanup);self.gateway=FakeGateway();self.gateway.role='admin';self.profiles={self.gateway.uid:self.gateway.identity('test')};self.store=SQLiteTestStore(os.path.join(self.tmp.name,'test.db'),self.profiles);self.app=create_app(self.gateway,{'TESTING':True,'SESSION_COOKIE_SECURE':False},self.store);self.client=self.app.test_client()
 def login(self,role,verified=False):
  self.gateway.role=role;self.gateway.verified=verified;self.profiles[self.gateway.uid]=self.gateway.identity('test');self.client=self.app.test_client();self.client.get('/sign-in/')
  with self.client.session_transaction() as s:csrf=s['csrf']
  return self.client.post('/sign-in/',data={'csrf':csrf,'email':'test@example.org','password':'example-password'})
 def post(self,role,**data):
  self.client.get('/workspace/'+role+'/')
  with self.client.session_transaction() as s:data['csrf']=s['csrf']
  return self.client.post('/workspace/'+role+'/services/action/',data=data)
 def test_admin_resource_crud(self):
  self.assertEqual(self.login('admin').status_code,303);self.assertEqual(self.post('admin',action='add',id='L-1',name='Sample laptop',kind='laptop').status_code,303)
  self.assertIn(b'Sample laptop',self.client.get('/workspace/admin/services/?resource_id=L-1').data)
  self.assertEqual(self.post('admin',action='add',id='L-1',name='Duplicate',kind='laptop').status_code,409)
  self.assertEqual(self.client.get('/workspace/admin/dsa/').status_code,200)
 def test_student_access_and_forbidden_action(self):
  self.assertEqual(self.login('student',True).status_code,303);self.assertEqual(self.post('student',action='add',id='L-1',name='Not permitted',kind='laptop').status_code,403)
  self.assertEqual(self.client.get('/workspace/student/dsa/').status_code,403);self.gateway.verified=False;self.assertEqual(self.client.get('/workspace/student/services/').status_code,403)
 def test_csrf_and_missing_configuration(self):
  self.login('admin');self.assertEqual(self.client.post('/workspace/admin/services/action/',data={'action':'undo'}).status_code,400)
  self.assertEqual(self.client.get('/workspace/admin/dsa/?size=999999').status_code,400)
