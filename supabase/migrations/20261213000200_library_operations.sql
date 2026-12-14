-- Apply after 20261213000100_library_access.sql, only in the LibConnect project.
-- Private transactional storage for small academic MVP; browser roles have no access.
begin;
create table libconnect_private.library_state (
 id integer primary key check (id=1),
 payload jsonb not null check (jsonb_typeof(payload)='object' and octet_length(payload::text)<=5500000),
 revision bigint not null default 0 check (revision>=0)
);
insert into libconnect_private.library_state(id,payload) values(1,'{"resources":[],"requests":[],"sessions":[],"undo_actions":[],"audit_logs":[]}'::jsonb);
alter table libconnect_private.library_state enable row level security;
revoke all on libconnect_private.library_state from public, anon, authenticated;
-- Separate server database login, no access to auth passwords or role edits.
-- Set its password and LOGIN explicitly in the SQL editor after migration.
do $$ begin
 if not exists(select 1 from pg_roles where rolname='libconnect_backend') then
  create role libconnect_backend nologin nosuperuser nocreatedb nocreaterole noinherit nobypassrls;
 end if;
end $$;
grant usage on schema public, libconnect_private to libconnect_backend;
grant select on public.profiles to libconnect_backend;
create policy backend_read_profiles on public.profiles for select to libconnect_backend using (true);
grant select, update(payload, revision) on libconnect_private.library_state to libconnect_backend;
create policy backend_read_state on libconnect_private.library_state for select to libconnect_backend using(id=1);
create policy backend_update_state on libconnect_private.library_state for update to libconnect_backend using(id=1) with check(id=1);
commit;
