# Connection Policy Implementation Plan

> **For agentic workers:** Use superpowers:executing-plans; implement inline and perform one independent whole-branch review.

**Goal:** 파일 기반 실행 설정과 독립된 등록/생존/인증 실패 정책을 제공한다.
**Architecture:** Config/RuntimeOptions가 기본값·TOML·CLI를 결합한다. Server는 연결 정책 상태를 소유하고 기존 이벤트 루프와 송신 큐를 사용한다.
**Tech Stack:** C++17, toml++ 3.4.0, spdlog, Python TCP tests.
**Spec:** `docs/superpowers/specs/2026-12-03-connection-policy-design.md`

## Global Constraints

- 기존 위치에서 사용자 변경 120초를 반영한다. main 직접 커밋 없이 PR로 제출한다.
- 기본 등록 제한 120초. 파일 없음은 기본값; 존재하는 잘못된 파일은 오류.
- 명시 설정값/비밀번호를 오류나 로그에 노출하지 않는다.

## Review Focus

- 설정 파일 경로/타입 오류와 CLI 옵션이 비밀번호 위치를 침범하지 않는지.
- 잘못된 설정에서도 help/version이 파일/소켓 없이 작동하는지.
- 미완성 입력, 잘못된 PONG, FD 재사용이 만료를 우회하지 않는지.
- 마지막 PASS 오류가 송신되기 전에 종료하거나 후속 pipelined 명령을 처리하지 않는지.
- IP 제한 상태의 만료·메모리 경계와 공유 IP 기존 연결 영향.

## Task 1: TOML 설정과 등록 제한

**Files:** `includes/Config.hpp`, `srcs/Config.cpp`, `includes/RuntimeOptions.hpp`, `srcs/RuntimeOptions.cpp`, `includes/Server.hpp`, `srcs/Server/Server.cpp`, `srcs/main.cpp`, `includes/Constant.hpp`, `tests/runtime_test.cpp`, `tests/integration.py`, `Makefile`, `tests/run.sh`, `third_party/tomlplusplus`, `ircserv.example.toml`.
**Interfaces:** `AppConfig`, `ConnectionConfig`, `LoadConfigFile(path, required, config)`, `ParseRuntimeOptions`; Server constructor accepts `const ConnectionConfig&` with default values.

- [x] RED: default 120, TOML/CLI precedence, missing default/explicit file, invalid types/ranges/keys, help/version side effects tests.
- [x] Implement pinned parser, config defaults, registration option and Server wiring; preserve existing logging CLI.
- [x] GREEN: unit/config and registration TCP expiry/cancel tests; update README and build/Docker integration.

## Task 2: PING/PONG and PASS policy

**Interfaces:** ConnectionConfig feeds monotonic connection policy state; Server sends PING, handles PONG and closes with bounded error flushing.

- [x] Record proposed PASS defaults in spec and state the implementation assumption before dependent work.
- [x] RED: clock boundary/state cancellation and TCP PING/PONG + PASS closure/ban fixtures.
- [x] Implement approved policy and CLI/config fields, structured logs, related PING/PONG token handling.
- [x] GREEN: full GCC/Clang UBSan/poller and Docker configuration smoke tests.
- [ ] Independent branch review; address findings, fetch/rebase latest main, submit one PR.

## 검증 기록

- Config 테스트 RED: `RuntimeOptions.connection` 미구현으로 컴파일 실패 → 기본값·TOML·CLI 우선순위 테스트 GREEN.
- 정책 테스트 RED: ConnectionPolicy 미구현으로 컴파일 실패 → 시간 경계·FD 재사용·잘못된 PONG·IP 이동 창·차단 만료·추적 용량 테스트 GREEN.
- 기존 PR #8 바이너리에서 PING/PONG 옵션 미지원 및 PASS 횟수 제한 부재를 재현한 뒤 새 TCP 테스트 7개 GREEN.
- GCC `make test test-poller`: 단위 실행 파일 7개, 빌드 정보 4개, 서버 EOF/error 회귀, 기존 TCP 18개, 관측 8개, 연결 정책 TCP 7개, Poller 5개 통과.
- Clang + UBSan: 단위·메타데이터·서버 이벤트·TCP 18개·관측 8개·연결 정책 7개 통과.
- macOS/FreeBSD 네이티브 빌드·실행은 환경 부재로 미검증.
- Docker: 이미지 빌드, UID 10001, 읽기 전용 TOML mount, CLI override, 등록 만료, PASS 제한, colon PING, 파일 로그 검증 통과. 테스트 컨테이너·볼륨 정리.
