# Testing TrapShack RGB

Everything here runs automatically on GitHub for every push and pull request
(`.github/workflows/checks-linux.yml` and `codeql.yml`). You can also run any
of it yourself on Linux or WSL.

| What | Command | What it catches |
|---|---|---|
| Unit tests | `./tests/run_tests.sh` | Logic bugs, memory errors, undefined behaviour (AddressSanitizer + UBSan) |
| Race check | `SANITIZER=thread ./tests/run_tests.sh` | Threads touching the same data at once (ThreadSanitizer) |
| Code scan | `./tests/scan.sh` | Crashes, leaks, use-after-move and similar defects found by reading the code (clang-tidy) |
| App run | `./tests/smoke/run_smoke.sh build/trapshackrgb` | The real app, headless, against six virtual devices: every page, effect, colour, sync, profile save/apply/delete, both dialogs, rescan. Screenshots + `report.txt` in `smoke-output/` |
| Security scan | GitHub CodeQL (automatic) | Security issues; results under the repo's **Security → Code scanning** tab |

## The test suites

- **engine** — the per-device worker thread: updates are coalesced, nothing is lost, it sleeps when idle.
- **sync** — the cross-brand sync engine: which devices it drives, frame pacing, zero work when off.
- **heat** — what is a good, warm and hot temperature, and the colour each gets.
- **fanprofile** — the fans' part of a profile: what is kept, and the fewest commands that bring it back.
- **reliability** — crash quarantine, freeze watchdog bookkeeping, boot retry and "forget after 3 boots".
- **lianli_tinyuz** — the compressor matches L-Connect's bytes exactly (reference fixtures).
- **lianli_effects** — every Lian Li effect renders the right frames.
- **lianli_wireless** — the full dongle protocol against simulated TX/RX dongles, including unplug/replug and L-Connect holding the receiver.
- **lianli_pairing** — pairing, unpairing and late-device discovery.
- **wled** — discovery, effects and live streaming against a fake WLED (`wled/fake_wled.py`).

`QUICK=1` skips the slow reliability suite. Build output goes to `build-tests/`.

## Reading a failed GitHub run

Open the run under the **Actions** tab. Each job lists which step failed. For
the app run, download the **smoke-screenshots** artifact at the bottom of the
run page: it has a screenshot of every screen and `report.txt` with a PASS/FAIL
line for each step.
