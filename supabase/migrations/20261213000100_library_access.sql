-- Apply once to a NEW LibConnect project, never the DPS database.
begin;
create schema if not exists libconnect_private;
revoke all on schema libconnect_private from public, anon, authenticated;
grant usage on schema libconnect_private to authenticated;

create table public.profiles (
  user_id uuid primary key references auth.users(id) on delete cascade,
  full_name text not null check (length(trim(full_name)) between 1 and 150),
  role text not null default 'student' check (role in ('admin','library_assistant','student')),
  library_id text check (library_id is null or (library_id = trim(library_id) and length(library_id) between 1 and 64)),
  library_id_validated boolean not null default false,
  active boolean not null default true,
  created_at timestamptz not null default now(),
  constraint verified_library_id check (not library_id_validated or (role = 'student' and library_id is not null))
);
create unique index profiles_library_id_unique on public.profiles (lower(library_id)) where library_id is not null;
alter table public.profiles enable row level security;
revoke all on public.profiles from public, anon, authenticated;
grant select on public.profiles to authenticated;
grant update (library_id_validated) on public.profiles to authenticated;

-- Necessary to avoid recursive policies on profiles. Only returns whether the
-- authenticated caller is an active admin. Not exposed as a Data API RPC.
create function libconnect_private.is_admin() returns boolean
language sql stable security definer set search_path = '' as $$
  select exists (select 1 from public.profiles p
    where p.user_id = (select auth.uid()) and p.role = 'admin' and p.active);
$$;
revoke all on function libconnect_private.is_admin() from public, anon, authenticated;
grant execute on function libconnect_private.is_admin() to authenticated;

create policy profile_read_self on public.profiles for select to authenticated
using (user_id = (select auth.uid()));
create policy admin_read_students on public.profiles for select to authenticated
using (role = 'student' and (select libconnect_private.is_admin()));
create policy admin_validate_students on public.profiles for update to authenticated
using (role = 'student' and (select libconnect_private.is_admin()))
with check (role = 'student' and (select libconnect_private.is_admin())
  and (not library_id_validated or (active and library_id is not null)));

create table public.library_validation_audit (
  id bigint generated always as identity primary key,
  student_user_id uuid not null,
  actor_user_id uuid,
  previous_value boolean not null,
  new_value boolean not null,
  recorded_at timestamptz not null default now()
);
alter table public.library_validation_audit enable row level security;
revoke all on public.library_validation_audit from public, anon, authenticated;
grant select on public.library_validation_audit to authenticated;
create policy admin_read_validation_audit on public.library_validation_audit for select to authenticated
using ((select libconnect_private.is_admin()));

-- A changed library ID, identity role, or disabled account must be revalidated.
create function libconnect_private.reset_validation() returns trigger
language plpgsql set search_path = '' as $$
begin
  if new.library_id is distinct from old.library_id or new.role is distinct from old.role
     or (old.active and not new.active) then
    new.library_id_validated := false;
  end if;
  return new;
end;
$$;
revoke all on function libconnect_private.reset_validation() from public, anon, authenticated;
create trigger profile_reset_validation before update on public.profiles
for each row execute function libconnect_private.reset_validation();

-- Definer required so authorized updates can append audit history without
-- granting students or admins direct audit insert/delete privileges.
create function libconnect_private.audit_validation() returns trigger
language plpgsql security definer set search_path = '' as $$
begin
  if new.library_id_validated is distinct from old.library_id_validated then
    insert into public.library_validation_audit(student_user_id,actor_user_id,previous_value,new_value)
      values(new.user_id,auth.uid(),old.library_id_validated,new.library_id_validated);
  end if;
  return new;
end;
$$;
revoke all on function libconnect_private.audit_validation() from public, anon, authenticated;
create trigger profile_audit_validation after update on public.profiles
for each row execute function libconnect_private.audit_validation();
commit;
