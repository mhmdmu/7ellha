# NFR-02 speed check (HLH-45)

**Requirement:** with up to 1,000 demo tickets, list, search and filter finish within 1 second on the reference machine.

**Result:** PASS. The slowest operation (list all 1,000 tickets) took 1.689 ms in the worst run, far below the 1,000 ms limit.

## How it was measured

- Test: `tests/test_perf_nfr02.cpp` (`nfr02_speed_check_with_1000_tickets`), run with `./scripts/dev.sh test --case nfr02_speed_check_with_1000_tickets`.
- Data: 1,000 tickets, 3 employees, 2 agents, all 4 statuses and all 4 priorities.
- Each operation goes through `TicketService`: one warm-up run, then 20 timed runs (`std::chrono::steady_clock`).
- The test also checks that every operation returns the expected number of rows, and fails if any run takes 1,000 ms or more.
- Measured twice: with an in-memory database and with a database file on disk (like the real application).

## Machine

- Date: 2026-12-31
- CPU: Intel(R) N95
- Cores / RAM: 4 / 15Gi
- OS: Linux 7.0.0-44-generic
- Build type: Release
## Timings

### In-memory database (1000 tickets, 20 runs each)

| Operation | Rows returned | Average (ms) | Worst (ms) |
|---|---|---|---|
| List all tickets (admin) | 1000 | 1.327 | 1.689 |
| List own tickets (employee) | 334 | 0.420 | 0.519 |
| List assigned tickets (agent) | 375 | 0.433 | 0.559 |
| List unassigned queue (admin) | 250 | 0.318 | 0.355 |
| Filter by status Open (admin) | 250 | 0.264 | 0.371 |
| Filter by priority Critical (admin) | 248 | 0.273 | 0.336 |
| Filter by status + priority (admin) | 62 | 0.142 | 0.195 |
| Search by ticket ID (admin) | 1 | 0.014 | 0.018 |

### Database file on disk (1000 tickets, 20 runs each)

| Operation | Rows returned | Average (ms) | Worst (ms) |
|---|---|---|---|
| List all tickets (admin) | 1000 | 1.291 | 1.621 |
| List own tickets (employee) | 334 | 0.406 | 0.474 |
| List assigned tickets (agent) | 375 | 0.389 | 0.485 |
| List unassigned queue (admin) | 250 | 0.283 | 0.366 |
| Filter by status Open (admin) | 250 | 0.282 | 0.354 |
| Filter by priority Critical (admin) | 248 | 0.280 | 0.344 |
| Filter by status + priority (admin) | 62 | 0.124 | 0.159 |
| Search by ticket ID (admin) | 1 | 0.019 | 0.023 |

## Conclusion

NFR-02 is met with a large margin. Every list, filter and search finished in under 2 ms in the worst run, so no code change or extra index is needed for 1,000 tickets.