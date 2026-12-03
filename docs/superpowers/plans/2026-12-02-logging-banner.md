# 로깅·배너 Implementation Plan

> **For agentic workers:** Use superpowers:executing-plans; implement and review the whole branch before submitting one PR.

**Goal:** 동기식 stdout/회전 파일 로그와 빌드 정보를 포함한 픽셀 배너를 제공한다.

**Architecture:** RuntimeOptions, Logging, BuildInfo, StartupBanner를 작은 모듈로 분리한다. 로깅 구현만 고정된 spdlog 헤더에 의존하며 서버는 구조화된 이벤트를 전달한다.

**Tech Stack:** C++17, spdlog 1.17.0, GNU make, Python 3, Docker.

**Spec:** `docs/superpowers/specs/2026-12-02-logging-banner-design.md`

## Global Constraints

- 동기식 stdout + 파일 출력, 기본 INFO/개발자 DEBUG, 명시 레벨 우선.
- 원시 요청·비밀번호·채널 키·대화 본문은 어떤 레벨에서도 기록하지 않는다.
- 기존 위치 인자와 인증·IRC 동작을 유지하며 별도 브랜치에서 한 PR로 제출한다.

## Review Focus

- 파일 열기/실행 중 기록 실패: CLI 테스트로 시작 실패와 /dev/full 진단 확인.
- 비 TTY·NO_COLOR·필드 제어 문자: 로그·배너 출력 테스트.
- 옵션 누락·오버플로·대시 비밀번호: 옵션 단위 테스트.
- 예외 경로·로거/서버 소멸 순서: 포트 충돌 및 시그널 종료 통합 테스트.
- 버전 없는 Git 아카이브·Docker·no-op 빌드: 생성기 및 컨테이너 검증.

## Task 1: 실행 설정·로거·빌드 정보·배너

**Files:** `includes/{RuntimeOptions,Logger,BuildInfo,StartupBanner}.hpp`, 대응 `srcs/*.cpp`, `scripts/generate_build_info.py`, `VERSION`, `third_party/spdlog`, `tests/runtime_test.cpp`, `Makefile`, `tests/run.sh`.

**Interfaces:** `ParseRuntimeOptions`, `Logging::{Initialize,Write,Shutdown,Escape}`, `GetBuildInfo`, `PrintStartupBanner`.

- [x] 옵션·escaping·파일 회전 계약 테스트를 먼저 작성하고 누락된 구현으로 실패하는지 확인한다.
- [x] spdlog 고정 소스와 라이선스, 빌드 메타데이터 생성기, 동기식 로거와 배너를 구현한다.
- [x] 옵션 우선순위·무색 배너·회전 파일·메타데이터와 no-op 생성 검증을 통과시킨다.

## Task 2: 서버 계측·CLI·Docker

**Files:** `srcs/main.cpp`, `srcs/Server/{Server,SocketMessageSender,MonotonicClock}.cpp`, `srcs/Server/Poller/*.cpp`, `srcs/Service/ChatService.cpp`, `includes/Server.hpp`, `tests/{integration,observability}.py`, `Dockerfile`, `.dockerignore`, `.gitignore`, `README.md`.

**Interfaces:** 기존 서버와 명령 계약을 유지하고 연결 종료 사유만 기본 인자로 추가한다.

- [x] 실제 프로세스의 stdout/파일/배너·민감정보·오류·종료 테스트를 작성하고 구현 전 실패를 확인한다.
- [x] main에서 설정과 로거 수명을 관리하고 연결·명령·인증·오류 지점에 이벤트를 추가한다. LOG_ON 원문 출력을 제거한다.
- [x] Docker 비특권 로그 디렉터리와 볼륨·추가 실행 옵션, README를 갱신한다.
- [x] 기본·Clang/UBSan 기존 회귀 테스트, 새 관측 테스트, Docker 로그 지속성을 검증한다.
- [x] 전체 변경 독립 리뷰와 diff 검사를 완료한다. 통합은 최신 main 기준 rebase 후 하나의 PR로 진행한다.

## 검증 기록

- 옵션 테스트 RED: 구현 전 RuntimeOptions 헤더 누락으로 컴파일 실패. 로깅 CLI 테스트 RED: 이전 바이너리의 `--help` 미지원으로 실패.
- `make test test-poller`: 단위 실행 파일 5개, 빌드 메타데이터 4개, 서버 EOF/error 회귀, TCP 18개, 관측 테스트 8개, Poller 5개 통과.
- Clang 18.1.3 + UBSan (`-fsanitize=undefined -fno-sanitize-recover=all`): 단위·메타데이터·서버 이벤트·TCP 18개·관측 8개 통과.
- Docker: Debian 이미지 빌드, UID 10001, 등록/PING, stdout·파일 기록, 볼륨 재사용 시 이전 시작/종료 로그 보존, `IRC_ARGS=--no-banner` 확인. 테스트 컨테이너와 볼륨 정리.
- macOS/FreeBSD의 네이티브 빌드와 kqueue 실행은 환경 부재로 미검증.

### 독립 리뷰 및 보완 (2026-12-03)

- 제어 문자·비 ASCII 바이트 escaping, 초기 오류 stderr escaping, listener/poller 오류의 fd·operation·errno 보존을 보완했다. 실패하는 회귀 테스트를 확인한 후 수정했으며 단위·서버 이벤트·통합 테스트로 검증했다.
- 소스 아카이브가 상위 Git 저장소의 revision을 가져오는 문제와 직접 Docker 빌드가 VERSION 변경을 무시하는 문제는 잘못된 배포 식별 정보를 출력하므로 수정 대상으로 판단했다. 아카이브 fixture 및 VERSION=9.8.7 Docker 이미지로 수정 전 오표시와 수정 후 올바른 표시를 확인했다. SOURCE_DATE_EPOCH=0도 검증했다.
- spdlog 파일 106개는 고정 아카이브와 바이트 단위로 비교했다. 원본을 유지하고 GitHub diff에서는 vendored로 접어 표시한다.
- 리뷰의 미판정 범위: macOS/FreeBSD 네이티브 실행은 환경 부재로 남긴다. vendored spdlog 내부 전수 리뷰는 수행하지 않고 고정 버전 원본 검증과 실제 sink 동작 테스트를 사용한다.
