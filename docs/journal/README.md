# Stronghold HD → Xbox 360 execution journal

Append-only project record for MASTER-PROMPT v7. Every session appends evidence; historical entries are never rewritten.

Statuses are evidence-based:
- GREEN — exact acceptance conditions for a W item passed.
- OPEN — evidence is incomplete.
- BLOCKED — an external resource or prerequisite prevents the next verification step; record resource, required action and workaround.

Canonical records: PORTLOG.md, DECISIONS.md, ERRORS.md, TODO-VERIF.md, BLOCKED.md, METRICS.md, SESSIONS/, and LOGS/.

## Live journal protocol

Every substantive work block appends a numbered `SESSIONS/SNNNN_*.md` record and a matching `PORTLOG.md` entry. Update `TODO-VERIF.md` and `BLOCKED.md` when gates or blockers change. Each record must include an ISO-8601 timestamp with offset, exact branch and HEAD, source hashes, commit IDs, workflow/run IDs, artifact hashes, test outcomes, unresolved blockers, and the next concrete action. Distinguish PASS from a skipped, pending, diagnostic, or failed gate. Never rewrite historical session records to make later results appear earlier; add a dated addendum instead. Journal status reflects the latest queried evidence, not background work.
