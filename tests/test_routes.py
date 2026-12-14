import unittest
from uuid import uuid4
from auth import AccessDenied, AuthError
try:
    from app import create_app
except ModuleNotFoundError as exc:
    if exc.name != 'flask': raise
    create_app=None

class FakeGateway:
    def __init__(self):
        self.uid=str(uuid4()); self.role='student'; self.verified=False; self.active=True; self.fail=None; self.updates=[]
    def login(self,email,password):
        if self.fail: raise self.fail
        if password!='example-password': raise AuthError('credentials','Unable to sign in.',401)
        return 'fake-test-token'
    def identity(self,token):
        if self.fail: raise self.fail
        return {'user_id':self.uid,'full_name':'Sample Test User','role':self.role,'library_id':'TEST-001' if self.role=='student' else None,'library_id_validated':self.verified,'active':self.active}
    def students(self,token): return []
    def validate_id(self,token,uid,verified): self.updates.append((uid,verified))
    def logout(self,token): pass

@unittest.skipUnless(create_app,'Flask dependency unavailable')
class RouteTests(unittest.TestCase):
    def setUp(self):
        self.gateway=FakeGateway(); self.app=create_app(self.gateway,{'TESTING':True,'SESSION_COOKIE_SECURE':False}); self.client=self.app.test_client()
    def csrf(self):
        self.client.get('/sign-in/')
        with self.client.session_transaction() as sess: return sess['csrf']
    def login(self,role='student',verified=False,password='example-password'):
        self.gateway.role=role; self.gateway.verified=verified
        return self.client.post('/sign-in/',data={'email':'sample@example.org','password':password,'csrf':self.csrf()})
    def test_public_pages(self):
        for url in ('/','/dashboard/','/sign-in/','/healthz'): self.assertEqual(self.client.get(url).status_code,200)
    def test_pending_student_denied(self):
        self.assertEqual(self.login().status_code,403)
        self.assertEqual(self.client.get('/workspace/student/').status_code,303)
    def test_verified_student_and_revocation(self):
        self.assertTrue(self.login(verified=True).location.endswith('/workspace/student/'))
        self.assertEqual(self.client.get('/workspace/student/').status_code,200)
        self.gateway.verified=False
        self.assertEqual(self.client.get('/workspace/student/').status_code,403)
    def test_staff_routes_and_student_denied(self):
        for role in ('admin','library_assistant'):
            self.client=self.app.test_client(); self.assertTrue(self.login(role).location.endswith('/workspace/'+role+'/'))
            self.assertEqual(self.client.get('/workspace/'+role+'/').status_code,200)
            self.assertEqual(self.client.get('/workspace/student/').status_code,403)
    def test_invalid_credentials(self): self.assertEqual(self.login(password='wrong').status_code,401)
    def test_invalid_csrf(self):
        self.csrf(); self.assertEqual(self.client.post('/sign-in/',data={'csrf':'☃'}).status_code,400)
    def test_admin_only_validation(self):
        self.login(verified=True); self.assertEqual(self.client.post('/workspace/admin/validate/',data={'action':'approve','user_id':self.gateway.uid}).status_code,403)
        self.client=self.app.test_client(); self.login('admin'); self.client.get('/workspace/admin/')
        with self.client.session_transaction() as sess: token=sess['csrf']
        self.assertEqual(self.client.post('/workspace/admin/validate/',data={'action':'approve','user_id':self.gateway.uid,'csrf':token}).status_code,303)
        self.assertEqual(self.gateway.updates,[(self.gateway.uid,True)])
    def test_unavailable_and_rate_limit(self):
        for status in (429,503):
            self.gateway.fail=AuthError('test','Try again later.',status); self.assertEqual(self.login().status_code,status)
    def test_logout(self):
        self.login(verified=True); self.client.get('/workspace/student/')
        with self.client.session_transaction() as sess: token=sess['csrf']
        self.assertEqual(self.client.post('/sign-out/',data={'csrf':token}).status_code,303)
        self.assertEqual(self.client.get('/workspace/student/').status_code,303)
    def test_private_cache_headers(self):
        self.login(verified=True); self.assertEqual(self.client.get('/workspace/student/').headers['Cache-Control'],'no-store')
