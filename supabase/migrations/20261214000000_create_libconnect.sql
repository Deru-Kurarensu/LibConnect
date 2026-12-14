-- Tables for the hosted (web) version of LibConnect.
-- A separate schema keeps them out of Supabase's public data API.
create schema if not exists libconnect;

create table libconnect.books (
    code   text primary key,
    title  text not null,
    author text not null,
    copies integer not null check (copies > 0)
);

create table libconnect.reservations (
    id           integer primary key,
    book_code    text not null references libconnect.books (code),
    student_id   text not null,
    student_name text not null,
    status       smallint not null check (status in (0, 1, 2)),
    unique (book_code, student_id)
);

create table libconnect.activity_log (
    id      bigint generated always as identity primary key,
    at      timestamptz not null default now(),
    message text not null
);

-- The server signs in as this role, which can touch only these tables.
-- Set its password separately; never commit it:
--   alter role libconnect_app with login password '...';
create role libconnect_app nologin;
grant usage on schema libconnect to libconnect_app;
grant select, insert, delete on libconnect.books, libconnect.reservations to libconnect_app;
grant select, insert on libconnect.activity_log to libconnect_app;
