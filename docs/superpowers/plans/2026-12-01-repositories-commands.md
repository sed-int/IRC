# Repositories and Polymorphic Commands Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task.

**Goal:** Implement the approved explicit repository, messaging and command boundaries.
**Architecture:** Hidden in-memory repositories; channel-owned membership map; injected service/sender; non-owning virtual command dispatch; scoped application lifetimes.
**Tech Stack:** C++98, BSD kqueue, make, Python 3 socket tests.
**Spec:** docs/superpowers/specs/2026-12-01-repositories-commands.md

## Global Constraints
- Preserve C++98, CLI and existing supported IRC commands.
- Keep README changes on their separate branch.
- No singleton state, repository-to-repository callbacks or exposed mutable containers.

## Review Focus
- Independent repository graphs and nickname reuse after rename/removal.
- N:M membership, role cleanup, invitation cleanup on user removal and channel recreation.
- Batch send duplicate/invalid IDs and successful queue count.
- Borrowed command lifetime and isolated dispatchers.
- EOF/QUIT, buffered commands after QUIT, shutdown and unavailable output connections.

### Task 1: Repository and service boundaries
**Files:** includes/{UserRepository,ChannelRepository,RepositoryFactory,MessageSender,ChatService}.hpp; srcs/Repository/*; srcs/Service/*; tests/core_test.cpp.
**Interfaces:** Repository factories return std::auto_ptr of interfaces; ChatService(UserRepository&, ChannelRepository&, MessageSender&); MessageSender::SendToUser and SendToUsers.
- [x] Write repository isolation, membership/role cleanup, nickname index and batch delivery tests; observe missing-contract failure.
- [x] Implement hidden repositories, map-based channel members, sender contract and service operations without network dependencies.
- [x] Compile/run core tests with C++98 and sanitizers.

### Task 2: Commands, transport and lifecycle
**Files:** includes/ICommand.hpp, includes/CommandDispatcher.hpp, per-command headers/sources, srcs/Server/*, srcs/main.cpp, Makefile, tests/{dispatcher_test.cpp,integration.py,run.sh}.
**Interfaces:** virtual ICommand::Execute; bool CommandDispatcher::Dispatch (true when found); explicitly shared output queue between SocketMessageSender and Server.
- [x] Write independent-registry and borrowed-lifetime tests; observe missing-interface failure.
- [x] Convert all 13 command hooks to classes; inject references and remove old DB/command/global accessor code.
- [x] Wire owned objects, graceful signal stop and connection cleanup; verify actual TCP behavior and normal/log builds.
- [x] Review the full change with an independent reviewer, address important findings, and commit the refactor.

## Progress
- Baseline build passed. Prior storage test reproduced cross-instance singleton interference.
- Previous socket draft passed channel/private messaging, operator commands and QUIT. PING tests used trailing-only tokens unsupported by the existing parser/handler; baseline fixtures will use positional tokens, preserving behavior.
- New spec supersedes the discarded plan; approved implementation continues without another approval gate.

- Core, dispatcher and output-queue suites passed; strict C++98 full build passed.
- Normal full suite: 10 TCP tests passed. Final expanded suite: all three unit executables and 13 TCP tests passed with strict C++98, LOG_ON and UBSan (no recovery).
- Independent read-only review completed. Addressed service boundary (command objects now delegate to service use cases), empty-nickname index protection, strict C++98 syntax, batch queue growth, deferred accepts for fd reuse, cancelled timer events and draining unread commands at EOF.
- Regression evidence: missing KICK arguments and QUIT immediately followed by EOF failed before fixes. Empty-nickname index and first-member operator tests failed before fixes. Full suite passed after fixes.
- Scope: broader IRC standard conformance remains unchanged; this is an architecture/lifecycle refactor, not a protocol expansion.

- Final verification: `make test CXXFLAGS='-std=c++98 -pedantic-errors -Wall -Wextra -Werror -O1 -g -DLOG_ON -fsanitize=undefined -fno-sanitize-recover=all -fno-omit-frame-pointer'` passed; `git diff --check` passed.
- Verification limitation: ASan hung before main in its macOS runtime initialization. A minimal executable reproduced the hang; a stack sample showed recursive ASan initialization/shadow-memory discovery. The stalled test was terminated and ASan is not claimed as passing. UBSan and normal runtime tests passed.
- Final review: independent reviewer completed a read-only pass. All identified architecture/lifecycle issues were addressed; broader protocol conformance was explicitly outside this refactor.
