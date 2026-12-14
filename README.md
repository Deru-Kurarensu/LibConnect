# LibConnect — Consolidated development release

> **Current setup (14 Dec 2026).** Deployed at https://mpc-libconnect.onrender.com from branch
> `feature/libconnect-portal`, with its own Supabase project `LibConnect` (both migrations
> applied). The database login password is stored only in Render. `db_check.py` writes
> "Database check: OK" or "FAILED" to the Render log at startup. All 43 tests pass with
> Flask installed. Live sign-in and the checks in `supabase/VERIFY.md` still need to be done.
A proposed Marikina Polytechnic College Library portal, built with Python Flask, HTML, CSS, minimal JavaScript and Supabase. The landing page and public directory remain available without authentication. Private workspaces are restricted to Admin, Library Assistant and Student. Students must have an active profile with a linked, validated library ID. There are no seeded institutional records or default passwords. Library policies and provisional branding require confirmation.

## What works in this release
- Public pages, filtering and theme switch.
- Email/password sign-in via Supabase Auth, with a trusted database profile checked on each protected request. No role dropdown and no local password storage.
- Separate private role workspaces. Admin-only library ID approval/revocation and validation audit history. Admin, Library Assistant and Student service workspaces implement resource management, FIFO requests, active sessions, laptop returns, PC allocation and laboratory reservations.
- CSRF tokens on POST, signed HttpOnly SameSite=Lax cookies, Secure cookies by default, no-store pages, restricted permissions, friendly validation and upstream error handling. No sign-up or online password reset yet; library personnel provision accounts.
- Sign-in fails closed when configuration is absent. Access tokens are deliberately short-lived: the session lasts at most 60 minutes or until the Supabase access token expires (whichever occurs first); automatic renewal and production session/rate-limit hardening remain future work. Logout clears the browser session and requests Supabase local logout; previously copied JWTs expire naturally. Never log or share credentials.

## 1. Create a dedicated Supabase project
Create a NEW LibConnect project; do not reuse MPC DPS. Run the SQL file `supabase/migrations/20261213000100_library_access.sql` in the new project's SQL Editor once. It creates profiles, RLS policies, column grants and validation audit triggers. Keep `libconnect_private` out of exposed Data API schemas. Make sure `public` is exposed and Auth email/password is enabled. Disable public signups for this admin-provisioned phase. Copy the project's HTTPS URL and **publishable** key (starts with `sb_publishable_`); no secret/service-role key needed.

### Provision accounts (manual, until registration is implemented)
In Supabase Authentication > Users, create/invite real authorized users with verified emails using a secure process. Do not invent institutional records or reuse passwords. Copy their actual Auth user UUIDs. In SQL Editor (trusted database operator only), insert the corresponding profiles with real names and, for students, the actual library ID. Example SQL templates below are deliberately commented and not executable until replaced with actual values:
```sql
-- insert into public.profiles(user_id,full_name,role)
-- values ('<actual-auth-uuid>', '<authorized-admin-name>', 'admin');
-- insert into public.profiles(user_id,full_name,role)
-- values ('<actual-auth-uuid>', '<authorized-assistant-name>', 'library_assistant');
-- insert into public.profiles(user_id,full_name,role,library_id)
-- values ('<actual-auth-uuid>', '<student-name>', 'student', '<official-library-id>');
```
Students default to unvalidated. Admin logs in and verifies each library ID against official library records before pressing Validate ID. Revocation blocks the next protected request. Changing a library ID or role, or disabling a profile, clears validation. Duplicate IDs (case-insensitive) are rejected. Role assignment and account provisioning are trusted SQL/dashboard operations for now, not user-editable. Never give students an administrator role. The validation panel lists at most 100 students and filters those locally; server-side search/pagination is a next-phase requirement for institutional scale.

## 2. Run locally
Python 3.11+ recommended. From project root:
```
python -m venv .venv
# Windows: .venv\Scripts\activate ; macOS/Linux: source .venv/bin/activate
pip install -r requirements.txt
```
Set environment variables in your shell (`.env.example` is documentation, not auto-loaded). On macOS/Linux:
```
export SUPABASE_URL='https://YOUR-PROJECT.supabase.co'
export SUPABASE_PUBLISHABLE_KEY='YOUR-PUBLISHABLE-KEY'
export FLASK_SECRET_KEY="$(python -c 'import secrets; print(secrets.token_hex(32))')"
export COOKIE_SECURE=0
python app.py
```
On Windows PowerShell use `$env:SUPABASE_URL = '...'` etc. Open http://127.0.0.1:5000. Without environment configuration, only public pages are available. For a dependency-free static preview: `python -m http.server 8000 --directory site`; static sign-in is intentionally disabled.

## 3. GitHub and Render
Create a private repository named `MPC-LibConnect`. Extract the archive, enter the LibConnect directory, and run:
```
git init
git add .
git commit -m "LibConnect landing, access control and DSA library workflows"
git branch -M main
git remote add origin https://github.com/YOUR-USERNAME/MPC-LibConnect.git
git push -u origin main
```
Connect the repository to a new Render Web Service or the provided `render.yaml` Blueprint. Choose Python, build `pip install -r requirements.txt`, start `gunicorn app:app`, health `/healthz`. Set `SUPABASE_URL`, `SUPABASE_PUBLISHABLE_KEY`, `LIBCONNECT_DATABASE_URL`, a strong stable `FLASK_SECRET_KEY` (Blueprint generates one) and `COOKIE_SECURE=1`. Never commit `.env`, tokens, or real student datasets. Configure Supabase Site URL to your actual Render URL for future Auth email flows. Test the new service before institutional adoption.

## 4. Verification
Run `python -m unittest discover -s tests -v`. The dependency-free auth unit tests and static checks run without Flask. Flask route integration tests require Flask and use a fake gateway; they do not connect to a real project. The live SQL/RLS checks in `supabase/VERIFY.md` must be performed after provisioning. Test all roles, invalid credentials, unvalidated and revoked student IDs, direct route access, failed CSRF, and network failures. Do not mark live tests passed until verified.

## 5. Enable the library operation database
After the first migration, run `supabase/migrations/20261213000200_library_operations.sql` in the NEW LibConnect project only. It initializes an empty private transactional JSONB state, with restricted RLS and a dedicated NOLOGIN `libconnect_backend` database role. Do not expose `libconnect_private` through the REST API. No library data is fabricated.

Using the trusted SQL Editor, set a newly generated strong password on `libconnect_backend` and enable LOGIN. The following is a commented template, not a real credential:
```sql
-- alter role libconnect_backend login password '<unique-strong-password>';
```
Use the project's copied **Session pooler** connection information (port 5432) and the custom database login, typically `libconnect_backend.<project-ref>` in the pooler username. URL-encode reserved password characters; keep the actual database URL only in Render's private environment or a local environment variable. For direct connections, use the custom role without the pooler suffix. Enable TLS (`sslmode=require` minimum; `verify-full` with the downloaded Supabase root certificate is recommended). See https://supabase.com/docs/guides/database/connecting-to-postgres. Do not use a shared DPS credential or expose the database URL to the browser. Set `LIBCONNECT_DATABASE_URL` and restart the app. If it is missing, operations fail closed with a service-unavailable message. The public directory does not expose live inventory yet.

The backend reconstructs the data structures from a persisted snapshot within each transaction. Writers acquire a PostgreSQL row lock before reading/writing state, preventing concurrent double allocation and duplicate booking. Every operation re-checks the trusted profile, including the student's validation, and checks student ownership and role. The database account has SELECT on profiles and SELECT/UPDATE on the state row only, no profile mutation or direct Auth access. Offline tests exercise equivalent serialized operations via SQLite; Flask never falls back to this fixture. The small snapshot design intentionally prioritizes simple atomicity for the academic MVP: 5 MB application limit, full snapshot reads/writes, no independent relational constraints on embedded records, and no institutional-scale pagination. Before production use, migrate to normalized tables, add database constraints, appropriate backups, audit retention and scalability tests. The previous authentication migration remains unchanged.

## 6. Workflow and DSA
- Admin adds, edits, searches and retires resource records; retirement removes a BST node without deleting historical references or reusing identifiers. Reversible edits use a LIFO stack. Unsafe undo is rejected; an admin may discard an obsolete undo entry, which is audited.
- Validated students join laptop/PC queues or request a predefined CCL slot, see their own requests/sessions, cancel pending/confirmed requests. One open request per service. Separate FIFO queues by service, with CCL queues additionally grouped by facility/time slot.
- Admin/assistant verifies and serves the head of the queue, rejects pending requests, confirms CCL reservations, checks in confirmed bookings, records no-shows and completes sessions. A resource in maintenance or active use cannot be allocated. A confirmed CCL reservation prevents another booking for that slot. Physical sessions must be closed before the next allocation, even if overdue.
- Linked List stores active sessions; Stack records reversible edits; Queue determines FIFO service; BST performs actual insertion/search/deletion/in-order traversal. ADTs encapsulate domain data. DSA dashboard shows actual linked nodes, queues, stack (admin only), BST links and measured synthetic benchmark. Full application latency includes rebuilding, validation, persistence and network time, which are not included in individual algorithm complexity.
- Provisional policy: two-hour laptop loans, one-hour PC sessions, one-hour CCL slots 08:00–17:00 Philippine time, 30-day advance booking, 15-minute check-in window. These constants are not verified MPC policies; adjust them in library.py after stakeholder approval. No auto-release of a physically occupied resource, no automatic overdue penalties. Expired unconfirmed CCL requests are cleared on successful mutations; staff can mark confirmed reservations no-show.

## 7. Verification and remaining work
Run `python -m unittest discover -s tests -v` with installed requirements. The suite includes domain, DSA, persistence/concurrency, template rendering and Flask route tests. No live cloud tests have been run. Follow `supabase/VERIFY.md` before deployment. GitHub Actions runs the suite after a push or pull request; no remote repository, push, commit or deployment has been made in this environment.

Still pending: real Supabase migration/connection verification, Flask route integration in an environment with installed dependencies, mobile/browser QA on protected screens, official ID verification workflow approval, self-registration/password recovery and secure automatic session renewal, staff provisioning UI, pagination, public live availability, configurable operating hours and durations, notifications, formal documentation and recorded demonstration. The current project is an academic prototype, not an official library service.
