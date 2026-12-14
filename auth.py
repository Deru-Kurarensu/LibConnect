"""Fail-closed authentication via Supabase Auth and RLS-protected profiles.
No privileged API key, fabricated users or password storage is needed.
"""
import json
import re
from urllib.parse import urlencode, urlsplit
from urllib.request import Request, build_opener, HTTPRedirectHandler
from urllib.error import HTTPError, URLError

ROLES = {'admin': 'Admin', 'library_assistant': 'Library Assistant', 'student': 'Student'}
FIELDS = 'user_id,full_name,role,library_id,library_id_validated,active'

class AuthError(Exception):
    def __init__(self, code, message, status=400):
        super().__init__(message); self.code=code; self.status=status

class AccessDenied(AuthError):
    def __init__(self, message='Your account does not have access. Contact library personnel.'):
        super().__init__('access_denied', message, 403)

def validate_credentials(email, password):
    email=email.strip().lower()
    if len(email)>254 or not re.fullmatch(r'[^\s@]+@[^\s@]+\.[^\s@]+',email) or not password or len(password)>1024:
        raise AuthError('invalid_input','Enter a valid email address and password.')
    return email,password

def authorize(profile, required=None):
    if not isinstance(profile,dict) or profile.get('active') is not True:
        raise AccessDenied('Your library account is not active or has not been provisioned. Contact the library administrator.')
    role=profile.get('role')
    if role not in ROLES or (required and role!=required): raise AccessDenied()
    if role=='student' and (profile.get('library_id_validated') is not True or not isinstance(profile.get('library_id'),str) or not profile['library_id'].strip()):
        raise AccessDenied('Your library ID has not been validated. Present your library ID to authorized library personnel before signing in.')
    return role

class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self,*args,**kwargs): return None

class SupabaseGateway:
    def __init__(self,url,key):
        parsed=urlsplit(url)
        if parsed.scheme!='https' or not parsed.hostname or parsed.username or parsed.password or parsed.path not in ('','/') or parsed.query or parsed.fragment or not key.startswith('sb_publishable_'):
            raise ValueError('Configure an HTTPS Supabase project URL and publishable key.')
        self.url=url.rstrip('/'); self.key=key; self.opener=build_opener(NoRedirect())
    @staticmethod
    def error_for(status, login=False):
        if status==429: return AuthError('rate_limit','Too many requests. Please try again later.',429)
        if login and status in (400,401,403,422): return AuthError('credentials','Unable to sign in. Check your email and password or contact library personnel.',401)
        if status==401: return AuthError('expired','Your session has expired. Please sign in again.',401)
        if status==403: return AccessDenied()
        if status==409: return AuthError('conflict','The record changed. Reload and try again.',409)
        return AuthError('unavailable','The library service is temporarily unavailable. Please try again later.',503)
    def request(self,path,*,method='GET',token=None,payload=None,login=False,prefer=None):
        headers={'apikey':self.key,'Accept':'application/json'}
        if token: headers['Authorization']='Bearer '+token
        if prefer: headers['Prefer']=prefer
        data=None
        if payload is not None:
            headers['Content-Type']='application/json'; data=json.dumps(payload).encode()
        req=Request(self.url+path,data=data,headers=headers,method=method)
        try:
            with self.opener.open(req,timeout=8) as response:
                raw=response.read(2_000_001)
                if len(raw)>2_000_000: raise ValueError('Response too large')
                return json.loads(raw) if raw else None
        except HTTPError as e:
            raise self.error_for(e.code,login) from None
        except (URLError,TimeoutError,OSError,ValueError) as e:
            raise self.error_for(503) from None
    def login(self,email,password):
        email,password=validate_credentials(email,password)
        result=self.request('/auth/v1/token?grant_type=password',method='POST',payload={'email':email,'password':password},login=True)
        token=result.get('access_token') if isinstance(result,dict) else None
        if not isinstance(token,str) or not token or len(token)>2800: raise self.error_for(503)
        return token
    def identity(self,token):
        user=self.request('/auth/v1/user',token=token)
        uid=user.get('id') if isinstance(user,dict) else None
        if not isinstance(uid,str) or not uid: raise AccessDenied()
        query=urlencode({'select':FIELDS,'user_id':'eq.'+uid,'limit':2})
        rows=self.request('/rest/v1/profiles?'+query,token=token)
        if not isinstance(rows,list) or len(rows)!=1 or not isinstance(rows[0],dict) or rows[0].get('user_id')!=uid: raise AccessDenied('No authorized library profile is linked to your account. Contact the library administrator.')
        authorize(rows[0]); return rows[0]
    def students(self,token):
        query=urlencode({'select':FIELDS,'role':'eq.student','order':'full_name.asc,user_id.asc','limit':100})
        rows=self.request('/rest/v1/profiles?'+query,token=token)
        if not isinstance(rows,list): raise self.error_for(503)
        return rows
    def validate_id(self,token,uid,verified):
        query=urlencode({'user_id':'eq.'+uid,'role':'eq.student','select':FIELDS})
        rows=self.request('/rest/v1/profiles?'+query,method='PATCH',token=token,payload={'library_id_validated':verified},prefer='return=representation')
        if not isinstance(rows,list) or len(rows)!=1: raise AuthError('not_found','Student record not found or you do not have permission.',404)
        return rows[0]
    def logout(self,token):
        self.request('/auth/v1/logout?scope=local',method='POST',token=token)
