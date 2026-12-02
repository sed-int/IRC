# C++17 최소 전환 Implementation Plan

> **For agentic workers:** Use superpowers:executing-plans to implement this plan task-by-task.

**Goal:** 기존 CLI·IRC 동작을 유지하면서 서버와 테스트를 C++17로 전환한다.

**Architecture:** 팩토리의 소유권 반환을 unique_ptr로 바꾸고 구현체는 make_unique로 생성한다. 기존 참조 주입과 객체 소멸 순서를 유지하며 빌드·테스트·문서의 기준을 일치시킨다.

**Tech Stack:** C++17, GNU make, GCC/Clang, epoll/kqueue, Python 3, Docker.

**Spec:** `docs/superpowers/specs/2026-12-02-cpp17-migration-design.md`

## Global Constraints

- 최소 전환만 수행한다. 로깅·소켓 소유 객체·chrono·optional·인터페이스 전반 정리는 후속 TODO다.
- 설계와 구현을 하나의 PR에 포함한다. 기존 사용자 변경은 건드리지 않는다.
- 실제 OS에서 실행한 검증만 통과로 기록한다.

## Review Focus

- 팩토리 인터페이스의 가상 소멸자와 참조 대상의 수명: 기존 테스트 및 코드 리뷰로 확인.
- CXX/CXXFLAGS 재정의 시 테스트 설정: Clang + 명시적 C++17/UBSan 플래그로 전체 테스트.
- 이전 표준의 오브젝트 재사용: 새 워크트리의 빌드와 별도 Docker 빌드로 확인.
- kqueue 팩토리 변경 누락: 소스 리뷰; 네이티브 실행 환경 부재는 제약으로 기록.
- 컨테이너의 실행·종료 동작: 실제 인증·메시지 전송·SIGTERM 종료 코드 확인.

## Task 1: C++17 최소 전환

**Files:** `Makefile`, `tests/run.sh`, `includes/{RepositoryFactory,EventPollerFactory}.hpp`, `srcs/main.cpp`, `srcs/Repository/InMemory{User,Channel}Repository.cpp`, `srcs/Server/Poller/{Epoll,Kqueue}Poller.cpp`, `tests/{core,sender,poller,server_event}_test.cpp`, `README.md`, `AGENTS.md`.

**Interfaces:** `CreateUserRepository()`, `CreateChannelRepository()`, `CreateEventPoller()` return `std::unique_ptr` of their existing interfaces; consumers keep borrowing references.

- [x] 기존 `make test-unit CXXFLAGS='-std=c++17 -pedantic-errors -Wall -Wextra -Werror -O1'`이 auto_ptr 경고 오류로 실패함을 확인한다.
- [x] 기본 표준을 C++17로 변경하고 소스·테스트의 auto_ptr를 unique_ptr로 교체한다. 각 팩토리는 make_unique로 구체 구현을 생성한다.
- [x] README와 AGENTS 기준을 갱신하고 과거 설계·검증 기록은 보존한다.
- [x] `make -j2 linux`, `make test`, `make test-poller`로 기본 GCC 빌드·회귀 테스트를 확인한다.
- [x] `make test test-poller CXX=clang++ CXXFLAGS='-std=c++17 -pedantic-errors -Wall -Wextra -Werror -O1 -g -fsanitize=undefined -fno-sanitize-recover=all'`로 Clang 및 UBSan 검증을 수행한다.
- [x] Docker 이미지를 빌드하고 두 클라이언트 인증·채널 메시지·SIGTERM 종료를 확인한다.
- [x] 코드 리뷰와 diff 검사를 마치고 검증 기록·TODO를 갱신한 뒤 구현 커밋을 만든다.
완료 후 최신 main으로 rebase 상태를 확인하고 전체 변경을 한 PR로 올린다.

## 검증 기록

- RED: GCC C++17 단위 빌드가 기존 auto_ptr의 deprecated-declarations 오류로 실패했다.
- GREEN: GCC 13.3.0 `make -j2 linux`, `make test test-poller` 통과. 단위 실행 파일 4개, 서버 EOF/오류 회귀 테스트, TCP 18개, poller 5개를 확인했다.
- Clang 18.1.3 + UBSan: 명시적인 C++17 플래그로 같은 전체 테스트와 poller 테스트 통과.
- Docker: C++17 컴파일 로그 확인, 이미지 빌드 성공, 두 클라이언트 인증·PING·JOIN·채널 메시지 성공, SIGTERM 종료 코드 0.
- macOS/FreeBSD C++17 네이티브 빌드·kqueue 실행은 환경 부재로 미검증이다.

- 전체 브랜치 독립 코드 리뷰에서 수정이 필요한 회귀·범위 이탈 없음. 최신 origin/main 기준 rebase와 diff 검사 통과.
