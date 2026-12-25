# Capture 99 — "Follow external clock rate" on the FW1814 with our driver,  (dev Mac, 2026-10-22)


**User report (2026-10-22, verbatim):** *"worked perfectly. it detects if unlocked and sees if is single speed or double speed. than, it change if not matching the speed range. in the range it can detect the correct rate and auto lock. worked PERFECT"*

So, as designed (RATE_FOLLOW_PLAN_v1): out of range -> one try of the other speed range; in range -> the exact rate, locked. The rates and starting points the user tried were not listed one by one (not logged here).

`state-after-test.txt`: registry state read by Claude after the test (read-only): loaded kext = the package's, `MASampleRate` 48000, `MARateLocked` 1, `MAExternalSyncRate` 48000.

