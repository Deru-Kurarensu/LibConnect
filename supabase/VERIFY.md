# Live verification after setup (pending)
Use test accounts and fictional test IDs in the NEW project only, not actual student data. Run with the actual authenticated user JWT (not SQL Editor as postgres, which bypasses RLS). Check Supabase Security Advisor and review all exposed tables and grants. Remove test accounts/records afterward.

| Check | Expected |
|---|---|
| Anonymous profile and audit select | denied |
| Student reads own profile | one row |
| Student reads another student's profile | no rows |
| Student PATCH own validation or role | no modification; permission error or zero rows |
| Assistant PATCH any validation | no modification |
| Active admin reads student profiles | succeeds, no other staff profiles except own |
| Admin PATCH student's validation true | succeeds only if student active with linked ID |
| Admin PATCH role or library ID through REST | denied by column grants |
| Admin revokes validation | subsequent protected student route denied |
| Disabled admin uses previously issued JWT | admin queries and updates blocked |
| Duplicate library ID differing only by case | unique constraint violation |
| Trusted operator changes a validated student's library ID | automatically resets validation |
| Admin validates or revokes ID | audit event includes actor and old/new values |
| Authenticated user attempts audit insert/update/delete | denied |
| Two invalid or expired account sessions | no access |

Review SQL and run actual verification using the connected project before deployment. The migration has not been executed in this workspace.

## Operations verification (migration 2)
Run both migrations in order and set the dedicated backend login and TLS connection URL. Confirm the backend can SELECT profiles and the state row but cannot UPDATE profiles, mutate authentication data, or access unrelated private tables. Verify anonymous/authenticated REST access cannot read or write private state; keep the schema unexposed. Verify service routes fail closed when configuration is missing. Run two independent authenticated sessions and simultaneous allocation requests; only one should succeed. Repeat with CCL slot conflict, student revocation before allocation, assistant/admin role separation, canceled requests, rollback on errors, maintenance and retired resources. Confirm all data persists across Render restart. Run Security Advisor, inspect grants, verify backups and remove fictional test accounts and records in a disposable test project before real use. Neither migration has been run against a live project here.
