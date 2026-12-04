# Parser Abstraction Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [x]`) syntax for tracking.

**Goal:** Separate IRC line parsing and command argument decoding from connection identity and service state changes.

**Architecture:** Inject IMessageParser into Server; pass an owning Message through CommandContext. Commands use pure Decode functions to construct named request values; ChatService retains ordered diagnostics, authorization and state changes. MODE uses a list of operations, not a general AST/visitor.

**Tech Stack:** C++17, existing Makefile, C++ assertions, Python TCP integration; no new dependencies.

**Spec:** ../specs/2026-12-03-parser-abstraction-design.md (approved 2026-12-04).

## Global Constraints

- Preserve wire responses, error priority, list partial success, trailing bytes, PING/PONG and authentication policies.
- Parser output owns strings; socket identity never comes from prefix. Keep CRLF framing in Server.
- Keep supported MODE letters itkol and existing single-sign grammar; no new IRC extensions.
- Work in /tmp/irc-parser on refactor/parser from origin/main 347e8fd; rebase before PR; do not merge.

## Review Focus

- Reusing parsed values or destroying input must not leak stale fields or dangling views (Task 1).
- Prefix spoofing and injected parser failures must not change authenticated identity or dispatch rejected lines (Task 1).
- Multiple errors must preserve command-specific order, especially MODE state errors before later argument errors (Task 2).
- Comma lists must preserve positional JOIN keys and existing per-command empty-item behavior (Task 2).
- Repeated MODE operations and a missing -o target must consume each argument once without corrupting later targets (Task 2).

### Task 1: Owning parsed messages and injected line parser

**Files:** includes/{Message,IMessageParser,IrcMessageParser,CommandContext,ICommand,CommandDispatcher,Server,*Command}.hpp; srcs/Protocol/IrcMessageParser.cpp; srcs/{main,Server/Server,Command/*/*,Command/CommandDispatcher}.cpp; tests/{parser,dispatcher,server_event}_test.cpp; Makefile; tests/run.sh. Remove srcs/Server/Message/Message.cpp after migration.

**Interfaces:** IMessageParser::Parse(std::string_view) const -> std::optional<Message>; Message owns prefix/command/parameters/trailing/message/rawMessage; CommandContext{int userId; const Message& message}; ICommand::Execute(const CommandContext&); CommandDispatcher::Dispatch(const CommandContext&); Server constructor takes IMessageParser& after IEventPoller&.

- [x] Reproduce lost fields after copying and residual parameters after reparse using the existing API. Run the old implementation and observe assertion failure.
- [x] Add parser tests for prefix, casing, blank/malformed lines, repeated spaces, absent/empty trailing, exact ending spaces, copied/moved results and expired input; migrate them to new API.
- [x] Implement stateless IrcMessageParser, owning Message, context and injection; migrate existing commands without changing service signatures yet.
- [x] Extend server event test to inject rejection/transformation and verify real dispatched identity. Run unit and TCP suites, expected all pass.
- [x] Commit coherent parser/context change.

### Task 2: Typed command requests and pure decoders

**Files:** includes/{CommandRequests,CommandParser,ChatService}.hpp; srcs/Protocol/{CommandParser,ModeParser}.cpp; srcs/Command/*/*.cpp; srcs/Service/*.cpp; tests/{command_parser_test.cpp,parser_integration.py}; Makefile; tests/run.sh.

**Interfaces:** namespace Protocol provides DecodeJoin/Part/Kick/Privmsg/Mode/Nick/Pass/User/Invite/Topic/Ping/Pong/Quit(const Message&) returning corresponding named request types. Requests explicitly represent missing fields and diagnostics. ModeRequest contains target, query, syntaxError, ordered ModeOperation{mode, argument, limit, error}; service checks diagnostics in original order. ChatService entry points accept const request references; no raw-vector compatibility overloads.

- [x] Characterize existing wire behavior: error priorities, comma lists, key matching, MODE invalid syntax, numeric boundary, no partial changes on validation error. Run against baseline binary.
- [x] Add unit expectations for typed requests and reproduce MODE missing-target argument reuse on TCP (known cursor defect); observe failure before fixing.
- [x] Implement pure decoders and move syntax/numeric validation out of service, preserving diagnostic order and per-command list policies. Convert simple commands and service entry points, then lists, then MODE.
- [x] Run decoder units and TCP characterization; expect existing behavior except documented memory/value/cursor bug fixes. Run full suite.
- [x] Commit request decoding and service boundary change.

### Task 3: Verification, documentation and PR

**Files:** README.md, design/plan verification records, tests as justified by review.

- [x] Update architecture and usage explanations; check TODO only after tests pass.
- [ ] Run GCC make test test-poller, Clang UBSan full suite, Docker build plus representative TCP smoke. Record native BSD unavailable.
- [ ] Obtain one independent whole-branch review; reproduce and fix important findings, rerun affected verification.
- [ ] Commit docs/fixes, fetch and rebase latest origin/main, inspect diff and commits, run needed post-rebase checks, push branch and create concise structured PR. Never merge.
