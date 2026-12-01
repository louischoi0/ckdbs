# `sim-forever.sh` on a phone (Termux)

The operator's spare host (2026-12-01): a Galaxy S24+ under Termux, running
`scripts/bs/sim-forever.sh` against `main` without end. What the runner does
is in its header; this file is the host's setup.

## Status

- [design] aarch64 + Android (Bionic, libc++) is a build this repository has
  not been built on. The x86-only paths have portable fallbacks
  (`src/storage/crc32c.cpp:6`, `include/kds/storage/page_latch.hpp:244`,
  [source-read] at `d85f7e71e`), but the first build on the phone is itself
  the test. A build failure lands in `reports/index.md` as `BUILD-FAIL`.
- [design] The sim's RNG is byte-identical across libstdc++ and libc++
  (`sim/rng.hpp:21`), but nothing pins the engine's own behaviour across the
  two standard libraries. Replay a phone failure **on the phone** first;
  that it replays on the Fedora host is a separate, unverified claim.
- [measured] `SF_HOME=… SF_URL=<local clone> SF_JOBS=2 SF_SEEDS=1 SF_MC_SEEDS=2
  SF_OPS=300 SF_ITERATIONS=1 scripts/bs/sim-forever.sh --once` on an x86
  Linux sandbox at `v3.5.3-123-gd85f7e71e`: 31 runs, 0 not ok; the failure
  path (cmd/out/minimize per run, `TIMEOUT` verdict) exercised with bad input.
  Nothing has been run on the phone yet.

## Setup

Native Termux (not proot: proot traps every syscall and slows the build).

```sh
pkg update
pkg install git cmake clang make findutils coreutils termux-services termux-api
git clone https://github.com/louischoi0/ckdbs.git ~/ckdbs-runner
```

The runner's own clone (`~/ckdbs-runner`) is only where the script comes
from; the tree under test is `$SF_HOME/src`, moved to `$SF_REF` each round.

Run it as a termux-services (runit) service so it restarts if it dies:

```sh
mkdir -p $PREFIX/var/service/sim-forever/log
cat > $PREFIX/var/service/sim-forever/run <<'EOF'
#!/data/data/com.termux/files/usr/bin/sh
termux-wake-lock
exec env SF_REF=main SF_JOBS=6 bash $HOME/ckdbs-runner/scripts/bs/sim-forever.sh 2>&1
EOF
ln -sf $PREFIX/share/termux-services/svlogger $PREFIX/var/service/sim-forever/log/run
chmod +x $PREFIX/var/service/sim-forever/run
sv up sim-forever        # sv down sim-forever / touch ~/sim-forever/stop
```

Logs: `$PREFIX/var/log/sv/sim-forever/current`. Results:
`~/sim-forever/reports/index.md`, failures under `~/sim-forever/failures/`.

## Android settings that decide whether it keeps running

- **Battery → Termux → Unrestricted**, otherwise Android suspends it.
- **Phantom process killer** (Android 12+) kills a Termux app's child
  processes past 32 across apps; `SF_JOBS` parallel sims plus the shell
  count. Turn it off: Developer options → *Disable child process
  restrictions*, or over adb:
  `adb shell settings put global settings_enable_monitor_phantom_procs false`.
- **Battery protection** (Settings → Battery → Protect battery, 80–85%):
  the phone is on the charger permanently.
- **Heat.** The runner waits `SF_COOL_SLEEP` seconds before a round while
  `/sys/class/power_supply/battery/temp` is above `SF_TEMP_MAX` (tenths of
  °C, default 420). If the file is unreadable it never waits. Start
  `SF_JOBS` low (4–6; `nproc` for the total) and raise it only if the index's minutes per
  round keep falling.

## A failure

`failures/<utc>-<label>/cmd` holds the binary's `git describe`, the verdict
and the whole command; `case.sim` the minimized case where the one-core loop
could shrink it. Replay with `~/sim-forever/build/ckdbs-sim --replay case.sim`.
A seed goes into `tests/testdata/sim_seeds.txt` by hand (`scripts/sim.sh`).
