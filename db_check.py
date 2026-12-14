"""Writes one line to the Render log saying whether the database is reachable.
Prints no connection details. Never stops the web server from starting."""
import os

try:
    import psycopg
    with psycopg.connect(os.environ['LIBCONNECT_DATABASE_URL'], connect_timeout=8) as conn:
        conn.execute('select id from libconnect_private.library_state').fetchone()
    print('Database check: OK', flush=True)
except Exception as error:
    message = str(error).replace(os.environ.get('LIBCONNECT_DATABASE_URL') or '\0', '<url>')
    print('Database check: FAILED:', message[:300], flush=True)
