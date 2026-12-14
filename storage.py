"""Transactional persistence; no in-memory production fallback.
A single locked JSONB snapshot keeps this small academic prototype atomic.
SQLite is used only for offline repository verification, not Flask deployment.
"""
import json
import sqlite3
from contextlib import closing
from auth import authorize, AuthError
from library import Library, blank_state, LibraryError

class PostgresStore:
    def __init__(self,dsn): self.dsn=dsn
    def run(self,profile,callback,write=False):
        try:
            import psycopg
            from psycopg.conninfo import conninfo_to_dict
        except ImportError:raise AuthError('unavailable','Library database driver is not installed.',503) from None
        try:
            mode=conninfo_to_dict(self.dsn).get('sslmode','require')
            if mode not in ('require','verify-ca','verify-full'):raise AuthError('unavailable','Encrypted database connection required.',503)
            with psycopg.connect(self.dsn,connect_timeout=5,sslmode=mode,options='-c statement_timeout=8000 -c lock_timeout=5000') as conn:
                with conn.cursor() as cur:
                    # Lock the shared state before reading, so concurrent workers use latest data.
                    cur.execute('select payload from libconnect_private.library_state where id=1'+(' for update' if write else ''))
                    row=cur.fetchone()
                    if not row:raise AuthError('unavailable','Library storage has not been initialized.',503)
                    def fresh(uid):
                        cur.execute('select user_id::text,full_name,role,library_id,library_id_validated,active from public.profiles where user_id=%s',(uid,));p=cur.fetchone()
                        return dict(zip(('user_id','full_name','role','library_id','library_id_validated','active'),p)) if p else None
                    current=fresh(profile['user_id']);authorize(current,profile['role'])
                    def eligible(uid):
                        try:return authorize(fresh(uid),'student')=='student'
                        except AuthError:return False
                    state=row[0];lib=Library(state);lib.profile_lookup=fresh;result=callback(lib,current,eligible)
                    if write:
                        encoded=json.dumps(state,ensure_ascii=False)
                        if len(encoded.encode())>5_000_000:raise LibraryError('Library storage limit reached. Contact the administrator to archive records.',409)
                        cur.execute('update libconnect_private.library_state set payload=%s::jsonb, revision=revision+1 where id=1',(encoded,))
                    return result
        except AuthError:raise
        except psycopg.Error:raise AuthError('unavailable','The library database is temporarily unavailable. Try again later.',503) from None

class SQLiteTestStore:
    """Offline transactional integration fixture, never enabled by app configuration."""
    def __init__(self,path,profiles):
        self.path=path;self.profiles=profiles
        with closing(sqlite3.connect(path)) as conn, conn:
            conn.execute('create table if not exists library_state(id integer primary key, payload text not null)')
            conn.execute('insert or ignore into library_state values(1,?)',(json.dumps(blank_state()),))
    def run(self,profile,callback,write=False):
        with closing(sqlite3.connect(self.path,timeout=5)) as conn, conn:
            conn.execute('begin immediate' if write else 'begin')
            current=self.profiles.get(profile['user_id']);authorize(current,profile['role'])
            state=json.loads(conn.execute('select payload from library_state where id=1').fetchone()[0])
            def eligible(uid):
                try:return authorize(self.profiles.get(uid),'student')=='student'
                except AuthError:return False
            result=callback(Library(state),current,eligible)
            if write:conn.execute('update library_state set payload=? where id=1',(json.dumps(state),))
            return result
