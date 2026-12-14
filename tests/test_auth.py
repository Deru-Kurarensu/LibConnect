import unittest
from auth import AccessDenied, AuthError, authorize, validate_credentials, SupabaseGateway

class AuthTests(unittest.TestCase):
    def profile(self, role='student', verified=False, active=True):
        return dict(user_id='u1', full_name='Example Student', role=role, library_id='L-1' if role=='student' else None, library_id_validated=verified, active=active)
    def test_unvalidated_student_denied(self):
        with self.assertRaises(AccessDenied): authorize(self.profile())
    def test_student_requires_nonblank_library_id(self):
        p=self.profile(verified=True); p['library_id']=' '
        with self.assertRaises(AccessDenied): authorize(p)
    def test_verified_student(self): self.assertEqual(authorize(self.profile(verified=True)), 'student')
    def test_staff_exempt_from_student_id_check(self):
        for role in ('admin','library_assistant'): self.assertEqual(authorize(self.profile(role)), role)
    def test_disabled_and_missing_and_unknown_role(self):
        for p in (None,self.profile(active=False),self.profile('superadmin')):
            with self.assertRaises(AccessDenied): authorize(p)
    def test_role_separation(self):
        with self.assertRaises(AccessDenied): authorize(self.profile(verified=True), 'admin')
    def test_credential_validation(self):
        self.assertEqual(validate_credentials('  PERSON@EXAMPLE.ORG ', ' pass '), ('person@example.org',' pass '))
        for email,password in [('', 'x'),('wrong','x'),('a@b.com',''),('a@b.com','x'*1025)]:
            with self.assertRaises(AuthError): validate_credentials(email,password)
    def test_public_key_only_and_https(self):
        for url,key in [('http://example.com','sb_publishable_a'),('https://example.com','sb_secret_a'),('https://example.com','')]:
            with self.assertRaises(ValueError): SupabaseGateway(url,key)
    def test_gateway_status_mapping(self):
        for code,expected in [(400,'credentials'),(429,'rate_limit'),(500,'unavailable')]:
            self.assertEqual(SupabaseGateway.error_for(code,True).code,expected)
    def test_profile_identity_is_checked(self):
        class Fake(SupabaseGateway):
            def request(self,path,**kwargs):
                if path=='/auth/v1/user': return {'id':'u1'}
                return [{'user_id':'other'}]
        with self.assertRaises(AccessDenied): Fake('https://example.com','sb_publishable_a').identity('token')
if __name__=='__main__': unittest.main()
