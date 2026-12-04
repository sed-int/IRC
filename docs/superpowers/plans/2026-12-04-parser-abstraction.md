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
- [x] Run GCC make test test-poller, Clang UBSan full suite, Docker build plus representative TCP smoke. Record native BSD unavailable.
- [x] Obtain one independent whole-branch review; reproduce and fix important findings, rerun affected verification.
- [x] Fetch and rebase latest origin/main, inspect diff and commits, run needed post-rebase checks.

검증 기록을 커밋한 뒤 브랜치를 push하고 공통 템플릿으로 PR을 생성한다. 병합은 하지 않는다.

## Verification record — 2026-12-04

- GCC `make test test-poller`: 단위 실행 파일 9개, 메타데이터 4개, 서버 이벤트 테스트, 기존 TCP 18개, 관측 8개, 연결 정책 TCP 8개, 파서 TCP 7개, poller 5개 통과.
- `make test test-poller CXX=clang++ CXXFLAGS='-std=c++17 -pedantic-errors -Wall -Wextra -Werror -O1 -g -fsanitize=undefined -fno-sanitize-recover=all'`: 위 전체 범위 통과. Makefile 기본값에 덮이지 않도록 컴파일러와 옵션을 make 인자로 지정했다.
- Docker `ft-irc:parser` 빌드와 컨테이너 TCP 파서 회귀 7개 통과. UID/GID 10001, 테스트 컨테이너 자동 삭제 확인.
- 최신 origin/main 347e8fd로 rebase: 이미 최신 상태. 이후 Linux 빌드, 파서 TCP 7개, diff 검사 통과.
- 독립 코드 리뷰: Critical/Important 없음. 새 IRC 문법 확장과 혼합 MODE 부호 지원은 이 리팩터링에 포함하지 않았다. 네이티브 BSD/macOS 실행은 환경 부재로 미검증.
- 비차단 후속: CommandParser.cpp의 목록 분리 주석은 PRIVMSG의 과거 구현을 정확히 설명하지 못한다. 과거 마지막 빈 수신자는 서비스에서 무시됐으며, 현재도 동일한 wire 동작을 유지한다.
- 의도한 결함 수정: Message 복사 필드 손실과 파싱 상태 잔류를 제거했다. `MODE #room -oo missing bob`은 없는 첫 대상에 401을 반환한 뒤 bob을 정상 처리한다. 기존 인자 재사용 결함은 TCP RED → GREEN으로 확인했다.
