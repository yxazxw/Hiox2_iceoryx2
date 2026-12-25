# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

**与用户交互请使用简体中文。** Always converse with the user in Simplified Chinese.

## Repository Layout

This directory holds the extracted release tarball; the project root is `iceoryx2-0.10.0/`. Run all commands from there. This copy is **not a git repository** (extracted from `iceoryx2-0.10.0.tar.gz`), so anything relying on `git ls-files` (e.g. `just lint ... markdown`, commit-msg checks) will not work here.

iceoryx2 is a zero-copy, lock-free, service-oriented inter-process communication (IPC) middleware with a Rust core and no central daemon. Messaging patterns: publish-subscribe, event, request-response, blackboard. Bindings: C, C++, Python. Targets many platforms (Linux, macOS, Windows, FreeBSD, QNX, `no_std`/bare-metal). MSRV 1.89, Rust edition 2024.

## Common Commands

`just` is the task runner (recipes in `.just/*.just`; `just <cmd> --help` shows options). Tests use `cargo nextest`, not the built-in test harness.

```sh
cd iceoryx2-0.10.0

just setup all                # one-time tooling: cargo-nextest, rust-script, jq, ...

just build sdk                # build main workspace
just build <package>          # build one package, e.g. just build iceoryx2
just build sdk --release      # or --profile dev-fast-build / release-fast-build for faster iteration

just test sdk                 # all tests (nextest, whole workspace)
just test <package>           # one package, e.g. just test iceoryx2-bb-container
cargo nextest run -p <package> <filter>   # a single test, e.g.
cargo nextest run -p iceoryx2-bb-container queue_tests
just test sdk --doc           # doctests
just test <package> --no_std  # run a package's *-tests-nostd sibling crate

just lint sdk rust --check    # cargo fmt check (use --fix to apply)
just verify sdk clippy        # clippy; CI runs with `-D warnings`
just verify sdk clippy -- --target <triplet>   # cross-compile check without a linker
just verify sdk std-propagation               # std-feature propagation check
just doc sdk rust             # API docs; targets: rust | c | cxx | python
```

Other workspaces live under `integrations/` (zenoh, ros2) and are addressed as `just build integrations-zenoh` etc.; the ROS 2 one requires a sourced ROS 2 environment. End-to-end tests (`*.exp` expect scripts under `internal/end-to-end-testing/` and the gateways) run via `just test-e2e <scope>`.

When touching C/C++ sources, CI enforces clang-format/clang-tidy; Python bindings use Poetry (`iceoryx2-ffi/python`).

## Architecture

Layered Rust workspace — dependencies point downward only:

- `iceoryx2/` — public API: `Node`, `service_builder`, ports (`publisher`/`subscriber`, `client`/`server`, `notifier`/`listener`, `reader`/`writer`), `waitset`, `config`. Services are identified by `ServiceName` + `MessagingPattern`; pick a backend via `node.service_builder(...).publish_subscribe::<T>().open_or_create()` with `ipc::Service`, `ipc_threadsafe::Service`, `local::Service`, or `local_threadsafe::Service`.
- `iceoryx2-cal/` — communication abstraction layer: storage, shared memory + `shm_allocator`, zero-copy connections, event/communication channels, reactor, monitoring. Each concept has swappable platform backends; every backend must satisfy the `iceoryx2-cal/conformance-tests` crate.
- `iceoryx2-bb/` — basic building blocks: POSIX wrappers (`posix`), `container` (queues, static strings/vectors), `lock-free`, `threadsafe`, `memory`, `system-types`, etc.
- `iceoryx2-pal/` — platform abstraction layer: raw OS bindings per platform plus `concurrency-sync` primitives.
- Above the core: `iceoryx2-ffi/` (C/Python FFI + `ffi-macros`), `iceoryx2-c` / `iceoryx2-cxx` (CMake packaging for C/C++), `iceoryx2-cli` (the `iox2` tool and `iox2-service`/`iox2-node`/`iox2-config`/`iox2-link` subcommands), `iceoryx2-gateway`, `iceoryx2-link`, `iceoryx2-services/discovery`, `iceoryx2-userland/record-and-replay`.

All iceoryx2 runtime state (nodes, services, shared memory files) lives under a configurable `global.root-path`; `Config` is loaded from `$PWD/config/iceoryx2.toml`, then `$HOME/.config/iceoryx2/iceoryx2.toml`, then `/etc/iceoryx2/iceoryx2.toml`. Every config key must be documented in `config/README.md` — CI enforces this (`internal/scripts/ci_check_description_vector_and_README.sh`).

## no_std Discipline (critical)

See `doc/development-setup/nostd-builds.md`. All crates *below* `iceoryx2` (cal, bb, pal, log) are no_std-first:

- The `std` feature must be **disabled by default**; gate all `std` usage behind `#[cfg(feature = "std")]` and use it only to augment the base no_std implementation (`#![cfg_attr(not(feature = "std"), no_std)]`).
- Clippy lints `alloc_instead_of_core`, `std_instead_of_alloc`, `std_instead_of_core` are enforced — prefer `core`/`alloc` paths.
- Each lib crate has a `*-tests-nostd` sibling crate that reruns its tests in a no_std environment; std-feature propagation is CI-verified via `just verify sdk std-propagation`.
- Unit tests are written once in a `tests-common` crate and instantiated per-target via `iceoryx2_bb_testing::test_harness!()` in the crate's `tests/tests.rs` plus the `generic-tests` crate — so a package ships `src/`, `tests/`, `tests-common/`, `tests-nostd/`. Edit the tests in `tests-common`, not the generated entry point.

## Conventions

- Every file needs the SPDX copyright header (Apache-2.0 OR MIT) — CI checks it (`internal/scripts/ci_test_spdx_license_header.sh`).
- Error handling: never return `Err(...)` directly — use `fail!(from self, with <err>, "...")` from `iceoryx2-bb-log` so the failure is logged at DEBUG. Never `panic!` directly — use `fatal_panic!`. Expensive misuse checks on hot paths become `debug_assert!` (note: `#[should_panic]` tests relying on `debug_assert!` need `#[cfg(debug_assertions)]`).
- Tests: always use `assert_that!` from `iceoryx2_bb_testing`. Never assert maximum runtimes; use `time_at_least`, and instantiate a `Watchdog` in tests that could deadlock (`assert_that!(|| cond, eq true, before Watchdog::default())`). Loom tests: `const fn` must get a `#[cfg(all(test, loom))]` non-const variant.
- Log levels: `TRACE` = resource create/destroy, `DEBUG` = error returns, `INFO`/`WARN`/`ERROR`/`FATAL` = user-facing; examples set the level via `set_log_level_from_env_or(LogLevel::Info)` (override with `IOX2_LOG_LEVEL`).
- Adding a new crate: register it in the root `Cargo.toml` workspace members **and** in `BUILD.bazel` (filegroup) + `WORKSPACE.bazel` (`crate_index` manifests), otherwise the bazel build breaks. Crate names need the `iceoryx2-` prefix and short paths. Dependency updates must stay in sync between `Cargo.lock` and `Cargo.Bazel.lock` (`CARGO_BAZEL_REPIN=1 bazel build //...`).
- Conformance-test and e2e-test authoring guides: `doc/how-to-write-conformance-tests.md`, `doc/how-to-write-end-to-end-tests.md`. Contributor FAQ with platform/bazel/loom gotchas: `FAQ_ICEORYX_DEVS.md`.
