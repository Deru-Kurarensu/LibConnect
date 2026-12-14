"""LibConnect public pages and protected account workspaces."""
import os
import secrets
import hmac
from pathlib import Path
from uuid import UUID
from datetime import timedelta
from flask import Flask, send_from_directory, jsonify, render_template, request, session, redirect, url_for, flash, g
from library import KINDS, LibraryError, TZ
from dsa import benchmark
from storage import PostgresStore
from auth import ROLES, AuthError, AccessDenied, SupabaseGateway, authorize, validate_credentials
SITE = Path(__file__).resolve().parent / 'site'


def create_app(gateway=None, config=None, service_store=None):
    app=Flask(__name__,static_folder=None)
    secret=os.environ.get('FLASK_SECRET_KEY','')
    configured_secret=len(secret)>=32
    app.config.update(SECRET_KEY=secret if configured_secret else secrets.token_hex(32), SESSION_COOKIE_HTTPONLY=True, SESSION_COOKIE_SECURE=os.environ.get('COOKIE_SECURE','1')!='0', SESSION_COOKIE_SAMESITE='Lax', SESSION_COOKIE_NAME='libconnect_session', MAX_CONTENT_LENGTH=16384, PERMANENT_SESSION_LIFETIME=timedelta(minutes=60), SESSION_REFRESH_EACH_REQUEST=False)
    if config: app.config.update(config)
    if gateway is None and configured_secret:
        try: gateway=SupabaseGateway(os.environ.get('SUPABASE_URL',''),os.environ.get('SUPABASE_PUBLISHABLE_KEY',''))
        except ValueError: pass
    if service_store is None and os.environ.get('LIBCONNECT_DATABASE_URL'):
        service_store=PostgresStore(os.environ['LIBCONNECT_DATABASE_URL'])
    def csrf_token():
        if 'csrf' not in session: session['csrf']=secrets.token_urlsafe(32)
        return session['csrf']
    app.jinja_env.globals['csrf_token']=csrf_token
    def check_csrf():
        expected=session.get('csrf',''); supplied=request.form.get('csrf','')
        if not expected or not supplied or not hmac.compare_digest(expected.encode(),supplied.encode()): raise AuthError('csrf','Your form expired. Reload the page and try again.',400)
    def access(role=None):
        token=session.get('access_token')
        if not token: raise AuthError('expired','Please sign in to continue.',401)
        if gateway is None: raise AuthError('unavailable','Account access is not configured yet.',503)
        profile=gateway.identity(token); authorize(profile,role); g.profile=profile; return profile
    @app.get('/')
    def home(): return send_from_directory(SITE,'index.html')
    @app.get('/dashboard/')
    def dashboard(): return send_from_directory(SITE/'dashboard','index.html')
    @app.route('/sign-in/',methods=['GET','POST'])
    def sign_in():
        if request.method=='GET':
            if session.get('access_token'):
                try: return redirect(url_for('workspace',role=authorize(access())))
                except AuthError as e:
                    if e.status in (401,403): session.clear()
            return render_template('login.html',ready=gateway is not None,email='')
        email=request.form.get('email','')
        try:
            check_csrf()
            if gateway is None: raise AuthError('unavailable','Sign-in is not configured yet. Contact library personnel.',503)
            email,password=validate_credentials(email,request.form.get('password',''))
            token=gateway.login(email,password)
            try: role=authorize(gateway.identity(token))
            except AuthError:
                try: gateway.logout(token)
                except AuthError: pass
                raise
            session.clear(); session.permanent=True; session['access_token']=token
            return redirect(url_for('workspace',role=role),code=303)
        except AuthError as e:
            return render_template('login.html',ready=gateway is not None,email=email,error=str(e)),e.status
    @app.get('/workspace/<role>/')
    def workspace(role):
        if role not in ROLES: return render_template('error.html',message='Page not found.'),404
        profile=access(role)
        students=gateway.students(session['access_token']) if role=='admin' else []
        return render_template('workspace.html',profile=profile,role=role,title=ROLES[role],students=students)
    @app.get('/workspace/<role>/services/')
    def operations(role):
        if role not in ROLES: raise AuthError('not_found','Page not found.',404)
        profile=access(role)
        if service_store is None: raise AuthError('unavailable','Library operations are not connected yet. Contact the library administrator.',503)
        search=request.args.get('resource_id','').strip()[:32]
        def get_view(lib,p,eligible):
            result=lib.view(p)
            if search:result['search']=lib.search_resource(search)
            return result
        data=service_store.run(profile,get_view)
        return render_template('operations.html',profile=profile,role=role,title=ROLES[role],data=data,kinds=KINDS)
    @app.post('/workspace/<role>/services/action/')
    def operation_action(role):
        if role not in ROLES: raise AuthError('not_found','Page not found.',404)
        profile=access(role);check_csrf()
        if service_store is None:raise AuthError('unavailable','Library operations are not connected yet.',503)
        action=request.form.get('action','')
        service_store.run(profile,lambda lib,p,eligible:lib.act(p,action,request.form,eligible),write=True)
        flash('Library record updated successfully.','success')
        return redirect(url_for('operations',role=role),code=303)
    @app.get('/workspace/<role>/dsa/')
    def dsa_dashboard(role):
        if role not in ROLES:raise AuthError('not_found','Page not found.',404)
        profile=access(role)
        if role not in ('admin','library_assistant'):raise AuthError('access_denied','This view is restricted to library personnel.',403)
        if service_store is None:raise AuthError('unavailable','Library operations are not connected yet.',503)
        data=service_store.run(profile,lambda lib,p,e:lib.view(p))
        try:size=int(request.args.get('size','127'))
        except ValueError:raise AuthError('invalid_input','Choose a valid benchmark size.') from None
        if size not in (31,127,1023):raise AuthError('invalid_input','Choose 31, 127 or 1023 records.')
        return render_template('dsa.html',profile=profile,role=role,title=ROLES[role],data=data,results=benchmark(size))
    @app.post('/workspace/admin/validate/')
    def validation():
        access('admin'); check_csrf()
        try: uid=str(UUID(request.form.get('user_id','')))
        except (ValueError,AttributeError): raise AuthError('invalid_input','Invalid student record.')
        action=request.form.get('action')
        if action not in ('approve','revoke'): raise AuthError('invalid_input','Invalid validation action.')
        gateway.validate_id(session['access_token'],uid,action=='approve')
        flash('Library ID validation updated. Student access will be checked on the next protected request.','success')
        return redirect(url_for('workspace',role='admin'),code=303)
    @app.post('/sign-out/')
    def sign_out():
        check_csrf(); token=session.get('access_token'); session.clear()
        if token and gateway:
            try: gateway.logout(token)
            except AuthError: pass
        return redirect(url_for('sign_in'),code=303)
    @app.get('/assets/<path:filename>')
    def assets(filename): return send_from_directory(SITE/'assets',filename)
    @app.get('/healthz')
    def health(): return jsonify(status='ok',phase='library_operations',auth_configured=gateway is not None,operations_configured=service_store is not None)
    @app.errorhandler(AuthError)
    def auth_error(e):
        if e.status==401:
            session.clear(); flash(str(e),'error'); return redirect(url_for('sign_in'),code=303)
        return render_template('error.html',message=str(e),profile=getattr(g,'profile',None)),e.status
    @app.errorhandler(413)
    def too_large(e): return render_template('error.html',message='The submitted form is too large. Go back and try again.'),413
    @app.errorhandler(500)
    def server_error(e): return render_template('error.html',message='Something went wrong. Please try again or contact library personnel.'),500
    @app.after_request
    def headers(response):
        response.headers['X-Content-Type-Options']='nosniff'
        response.headers['Referrer-Policy']='strict-origin-when-cross-origin'
        response.headers['X-Frame-Options']='DENY'
        response.headers['Content-Security-Policy']="default-src 'self'; object-src 'none'; frame-ancestors 'none'; base-uri 'self'; form-action 'self'"
        if not request.path.startswith('/assets/'):
            response.headers['Cache-Control']='no-store'
        if app.config['SESSION_COOKIE_SECURE']: response.headers['Strict-Transport-Security']='max-age=31536000'
        return response
    return app

app=create_app()
if __name__=='__main__': app.run()
