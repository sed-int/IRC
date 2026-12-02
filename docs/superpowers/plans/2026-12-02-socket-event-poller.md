# Socket Event Poller Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking. User approved inline execution on a separate branch: `feat/socket-event-poller`.

**Goal:** 소켓 이벤트를 추상화하여 기존 kqueue 지원을 유지하면서 Linux epoll 및 Docker 실행을 지원한다.

**Architecture:** Server에 IEventPoller를 주입하고 OS별 구현은 생성 함수 뒤에 숨긴다. 송신 큐는 OS 이벤트를 보관하지 않으며 인증 만료 시점은 공통 코드가 관리한다.

**Tech Stack:** C++98, POSIX sockets, kqueue, epoll LT, GNU make, Python 3 standard-library TCP tests, Docker.

**Spec:** [소켓 이벤트 설계](../specs/2026-12-02-socket-event-poller.md)

## Global Constraints

- C++98, 기존 CLI `ircserv <port> <password>`, IRC 명령 동작을 유지한다.
- Linux는 epoll LT, macOS/FreeBSD는 kqueue의 기존 level-triggered 동작을 사용한다.
- 새 외부 런타임 라이브러리를 추가하지 않는다.
- 접속 후 인증 제한은 기존 10초를 유지한다. 이벤트 대기는 최대 200ms로 제한한다.
- 소켓 생성·accept·read/write·close 및 IRC 처리는 Server에 남긴다.
- ET, 멀티스레드, 범용 Reactor 프레임워크, poll/select 백엔드, IRC 기능 확장은 제외한다.
- Linux Dockerfile과 사용 가이드는 Linux 동작 검증 다음 단계에 포함한다. FreeBSD VM 컨테이너는 만들지 않는다.

## Review Focus

- 데이터가 계속 오는 미인증 연결도 10초 이후 정리되고, 인증 완료 연결은 취소된 만료로 종료되지 않는다. Task 1/4.
- 쓰기 감시를 끈 뒤에도 읽기가 동작하고, 부분 전송에서 메시지가 잘리거나 중복되지 않는다. Task 2/3/4.
- EOF와 읽기/쓰기 알림이 겹쳐도 마지막 명령을 처리하고 종료된 연결에 다시 쓰지 않는다. Task 2/3/4.
- 연결 종료와 재접속이 겹쳐도 오래된 이벤트·만료·송신 목록이 재사용된 fd에 적용되지 않는다. Task 1/4.
- 등록 실패, EINTR, 종료 시그널에서 fd를 누수하거나 서버가 종료를 무한히 기다리지 않는다. Task 2/3/4/5.

## 파일 배치

| 파일 | 책임 |
| --- | --- |
| `includes/IEventPoller.hpp` | SocketEvent, 공통 순수 가상 인터페이스 |
| `includes/EventPollerFactory.hpp` | 생성 함수 선언 |
| `srcs/Server/Poller/KqueuePoller.cpp` | 숨긴 kqueue 구현과 생성 함수 |
| `srcs/Server/Poller/EpollPoller.cpp` | 숨긴 epoll 구현과 생성 함수 |
| `includes/ConnectionDeadlines.hpp`, `srcs/Server/ConnectionDeadlines.cpp` | 공통 만료 시점 관리 |
| `includes/MonotonicClock.hpp`, `srcs/Server/MonotonicClock.cpp` | 단조 시계 밀리초 조회 |
| `includes/OutgoingMessageQueue.hpp`, `srcs/Server/OutgoingMessageQueue.cpp` | OS 독립 송신 변경 목록 |
| `includes/Server.hpp`, `srcs/Server/Server.cpp`, `srcs/main.cpp` | 주입·이벤트 처리·시간 관리 연결 |
| `includes/Constant.hpp`, `Makefile`, `tests/run.sh` | 상수 이름·OS별 소스 선택·테스트 실행 |
| `tests/sender_test.cpp`, `tests/deadlines_test.cpp`, `tests/poller_test.cpp`, `tests/server_event_test.cpp`, `tests/integration.py` | 공통 계약·이벤트 조합·실제 네트워크 검증 |
| `Dockerfile`, `.dockerignore`, `README.md` | Linux 이미지와 실행 안내 |

## Task 1: 송신 큐와 인증 만료를 OS에서 분리

**Files:** 송신 큐 두 파일, ConnectionDeadlines 두 파일, `tests/sender_test.cpp`, `tests/deadlines_test.cpp`, `tests/run.sh`.

**Interfaces:** 기존 Open/Close/Enqueue/FindBuffer 유지. `const std::vector<int>& GetPendingWrites() const`, `void ClearPendingWrites()`가 GetEvents/ClearEvents를 대체한다. `ConnectionDeadlines`는 `<stdint.h>`의 `uint64_t`를 사용해 다음 메서드를 제공한다.

```cpp
void Schedule(int fd, uint64_t nowMs, unsigned int timeoutMs);
void Cancel(int fd);
int NextWaitMs(uint64_t nowMs, int maxWaitMs) const;
void GetExpired(uint64_t nowMs, std::vector<int>& fds) const;
```

- [x] `sender_test.cpp`에 다음 검증을 먼저 추가: Enqueue(fd, "") 뒤 pending 목록은 비어 있음; 빈 버퍼에 두 번 추가하면 fd는 한 번만 있음; Close 후 목록과 버퍼 모두 제거; 같은 fd를 Open해도 이전 데이터 없음.
- [x] `deadlines_test.cpp`에 고정 시각 검증 추가: Schedule(12, 1000, 10000) 후 10999에서는 미만료, 11000에서는 만료; NextWaitMs(1000, 200)==200, NextWaitMs(10999, 200)==1, NextWaitMs(11000, 200)==0; Cancel 후 만료 결과 없음; 같은 fd 재등록은 새 마감만 적용.
- [x] 새 테스트를 `tests/run.sh`에 연결하고 `make test-unit` 실행. 누락된 인터페이스 때문에 실패하는 것을 확인한다.
- [x] 송신 큐 변경 목록과 fd별 만료 map을 구현한다. 만료 조회는 출력 목록을 교체하며 항목 삭제는 Cancel로 수행한다. 송신 큐 추가 실패 시 버퍼와 목록의 일관성을 유지한다.
- [x] `make test-unit`으로 Linux에서도 sys/event.h 없이 세 기존 단위 실행 파일과 새 만료 테스트가 통과하는지 확인한다. 전체 서버의 기존 호출부는 Task 2에서 교체한다.
- [x] 변경 파일을 검토하고 `refactor: decouple output queue and connection deadlines from kqueue`로 체크포인트 커밋한다.

## Task 2: 공통 계약과 kqueue 구현을 Server에 연결

**Files:** IEventPoller/EventPollerFactory 헤더, KqueuePoller.cpp, MonotonicClock 두 파일, Server 두 파일, main.cpp, Constant.hpp, Makefile, tests/run.sh, tests/poller_test.cpp.

**Interfaces:**

```cpp
struct SocketEvent {
    int fd;
    bool readable, writable, peerClosed, error;
};
class IEventPoller {
public:
    virtual ~IEventPoller() {}
    virtual void Add(int fd) = 0;
    virtual void SetWriteEnabled(int fd, bool enabled) = 0;
    virtual void Remove(int fd) = 0;
    virtual void Wait(std::vector<SocketEvent>& events, int timeoutMs) = 0;
};
std::auto_ptr<IEventPoller> CreateEventPoller();
uint64_t MonotonicMilliseconds();
Server(int port, UserRepository& users, ChatService& chat,
       CommandDispatcher& commands, OutgoingMessageQueue& output,
       IEventPoller& poller);
```

- [x] 동일 소스로 각 OS에서 실행할 `poller_test.cpp` 작성. socketpair로 Add 후 데이터 도착을 확인; 일부만 읽고 다시 Wait하면 readable; 쓰기 감시 활성화/해제 후 readable 유지; Remove 두 번 호출 가능; Remove 후 기존 fd 이벤트 없음; Wait 출력에 전 호출 이벤트가 남지 않음. 테스트가 각 syscall의 구체적 이벤트 묶음 순서에 의존하지 않게 한다.
- [x] 같은 테스트에 Add(-1), 중복 Add, 미등록 fd의 SetWriteEnabled가 예외를 반환하고 이후 정상 등록·대기는 계속 동작하는 검증을 추가한다. Poller 소멸 뒤 socketpair가 여전히 통신되는지 확인해 소켓 소유권을 검증한다.
- [ ] `make test-poller` 타깃을 연결하고 macOS/FreeBSD에서 계약 테스트가 미구현으로 실패하는지 확인한다. Linux에는 Task 3 전까지 epoll 구현이 없음을 명시한다.
- [x] 숨긴 KqueuePoller를 구현한다. 등록은 즉시 적용하고 읽기/쓰기 이벤트를 fd별로 병합한다. EV_CLEAR를 사용하지 않는다. 변경 syscall의 EINTR은 재시도하며 오류를 성공으로 바꾸지 않는다. 이미 제거된 쓰기 필터를 끄는 동작은 안전하게 처리한다.
- [x] 단조 시계 조회를 구현한다. Linux/FreeBSD 및 현대 macOS에서 `clock_gettime(CLOCK_MONOTONIC)`를 사용하고 실패는 예외로 보고한다. 공개 코드의 시간 단위는 밀리초로 통일한다.
- [x] Server에 Poller와 ConnectionDeadlines를 연결한다. 생성 함수의 소유자는 main에 두고 Server보다 먼저 생성한다. 기존 set/cancelConnectionTimeout과 mKq/mKeventTimerExist를 제거한다. 상수 이름은 `M_SERVER_EVENT_BUFFER_SIZE`로 바꾼다.
- [x] 이벤트 처리 순서 구현: 송신 변경 반영 → 마감과 200ms로 대기 제한 → 소켓 이벤트 처리 → 현재 시각으로 만료 정리 → 예약한 accept. 읽기 처리에서 QUIT으로 닫혔다면 같은 이벤트의 쓰기를 건너뛴다. 소켓 등록·초기화 실패 시 부분 등록과 fd를 정리한다.
- [x] Makefile에서 uname 기준 Darwin/FreeBSD에 kqueue 소스를 선택하고 미지원 OS는 명확히 실패시킨다. 재귀 make는 `$(MAKE)`로 호출한다. FreeBSD 사용 명령은 GNU make인 `gmake`로 문서화할 준비를 한다. `tests/run.sh`의 소스 조회도 전달받은 MAKE를 사용해 BSD make로 잘못 호출하지 않게 한다.
- [ ] macOS에서 `make test-unit`, `make test-poller`, `make test` 또는 FreeBSD에서 동일한 `gmake` 명령으로 기존 동작을 검증한다. 실행 환경이 없으면 미검증 항목을 기록하고 Linux 작업을 계속하되 전체 지원 완료를 주장하지 않는다.
- [x] `refactor: isolate kqueue behind socket event poller`로 체크포인트 커밋한다.

## Task 3: Linux epoll LT 백엔드 추가

**Files:** EpollPoller.cpp, Makefile, tests/poller_test.cpp. Task 2의 인터페이스를 그대로 구현한다.

- [x] Makefile에 Linux 소스 선택을 추가하고 `make test-poller`를 실행해 미구현 실패를 확인한다.
- [x] epoll_create1/epoll_ctl/epoll_wait로 숨긴 EpollPoller를 구현한다. EPOLLET와 EPOLLONESHOT은 사용하지 않는다. EPOLLIN과 EPOLLRDHUP을 기본 감시하고 EPOLLOUT만 변경한다. 관심 마스크를 보관해 같은 상태 변경은 안전하게 무시한다.
- [x] EPOLLIN/OUT/RDHUP/HUP/ERR를 공통 이벤트로 변환한다. HUP/RDHUP을 즉시 close와 동일시하지 않는다. Add 중복은 프로그래밍 오류로, Remove 미등록은 안전한 no-op으로 처리한다. 변경 syscall EINTR은 재시도하고 Wait EINTR은 빈 결과로 반환한다.
- [x] 공통 테스트에 쓰기 가능 상태에서 데이터도 들어오는 조건을 추가한다. 제한된 반복 대기 안에 읽기·쓰기를 모두 관측하고, SetWriteEnabled(false) 뒤 데이터가 계속 수신되는지 검증한다. 각 Wait가 항상 두 플래그를 함께 반환한다고 가정하지 않는다.
- [x] `make`, `make test-unit`, `make test-poller`, `make test` 실행. Linux에서 기존 13개 TCP 테스트와 새 공통 테스트가 통과해야 한다.
- [x] `feat: support level-triggered epoll on Linux`로 체크포인트 커밋한다.

## Task 4: 이벤트·만료·종료 회귀 검증

**Files:** tests/integration.py, tests/poller_test.cpp, tests/run.sh 및 발견한 결함의 해당 구현 파일.

- [x] 통합 테스트 추가: 미등록 연결을 10초 이후 허용 오차 2초 안에 종료; 지속 입력 중인 미인증 연결도 종료; 인증 완료 연결은 10초 이후 PING에 응답. 경계 시간 계산 자체는 Task 1의 고정 시각 테스트로 검증한다.
- [x] 느린 수신 테스트 추가: 제한된 수신 버퍼와 여러 정상 길이 메시지로 송신 적체를 만들고 이후 모두 읽어 순서·누락·중복을 검증한다. Poller socketpair 테스트에서도 비차단 송신이 EAGAIN에 도달하게 해 상대가 읽은 뒤 writable 복귀를 검증한다. 제한 시간과 정리 로직을 둔다.
- [x] 기존 QUIT+EOF 및 재접속 테스트를 확장한다. 미인증 연결 종료 후 새 인증 연결이 이전 마감 때문에 종료되지 않아야 한다. 재접속된 사용자에게 이전 연결의 송신 데이터가 전달되지 않아야 한다.
- [x] EINTR 계약 테스트를 추가한다. 종료하지 않는 시그널 핸들러와 알람으로 대기를 깨워 빈 결과 반환 및 다음 호출 정상 동작을 확인한다. Server는 유휴 상태와 메시지 처리 상태 모두 기존 SIGINT로 정상 종료되어야 한다.
- [x] 새 테스트 실패가 있으면 해당 생명주기 구현을 수정하고 실패한 테스트를 재실행한다. `make test-unit`, `make test-poller`, `make test`를 Linux 및 사용 가능한 macOS/FreeBSD에서 실행한다.
- [x] `make test CXXFLAGS='-std=c++98 -pedantic-errors -Wall -Wextra -Werror -O1 -g -fsanitize=undefined -fno-sanitize-recover=all'`와 같은 플래그의 `make test-poller` 실행. 테스트 실행기에 CXXFLAGS와 MAKE 전달이 유지되는지 확인한다.
- [x] `git diff --check`를 실행하고 플랫폼별 결과 및 미검증 환경을 기록한다. `test: cover cross-platform socket event lifecycle`로 체크포인트 커밋한다.

## Task 5: Linux Docker 이미지와 사용 안내

**Files:** Dockerfile, .dockerignore, README.md, srcs/main.cpp, tests/integration.py.

**Interfaces:** 컨테이너 ENTRYPOINT는 ircserv이며 포트·비밀번호는 기존 CLI 인자로 전달한다. 이미지에 비밀번호를 저장하지 않는다. SIGTERM도 기존 stopRequested 경로로 처리한다.

- [x] 통합 테스트에 SIGTERM 종료 시 프로세스가 제한 시간 내 정상 종료하는 검증을 추가하고 현재 미지원 동작을 확인한다.
- [x] main의 기존 시그널 처리에 SIGTERM을 연결하고 통합 테스트를 실행한다.
- [x] 구현 시점에 지원 상태를 확인한 동일 Debian 릴리스의 빌드·실행 이미지를 선택해 멀티스테이지 Dockerfile을 작성한다. 빌드 단계에만 C++ 컴파일러와 GNU make를 설치하고 실행 단계에는 바이너리 및 필요한 런타임 라이브러리만 포함한다. 비특권 사용자와 exec 형식 ENTRYPOINT를 사용한다. 라이브러리 요구사항은 생성 바이너리의 실제 동적 의존성으로 확인한다.
- [x] .dockerignore에 .git, 로컬 설정·자격 증명 디렉터리, 기존 바이너리·오브젝트·의존성 파일을 제외한다. 소스와 Makefile은 빌드 컨텍스트에 포함한다.
- [x] `docker build -t ft-irc:local .` 실행 후 `docker run -d --name ft-irc-smoke -p 127.0.0.1:16667:6667 ft-irc:local 6667 test-password`로 시작한다. 기존 Python Client 헬퍼를 재사용해 인증·PING·두 클라이언트 JOIN/PRIVMSG를 확인한다.
- [x] `docker stop -t 3 ft-irc-smoke` 후 inspect로 종료 코드 0인지 확인하고 테스트 컨테이너를 정리한다. 필요 이상으로 빌드·테스트를 반복하지 않는다.
- [x] README에 Linux/macOS의 make, FreeBSD의 gmake, 플랫폼별 백엔드, Docker 빌드·실행·접속·종료 예시를 추가하고 관련 TODO를 실제 검증 범위에 맞춰 갱신한다.
- [x] `git diff --check`와 최종 변경 범위를 확인하고 `feat: package Linux IRC server for Docker`로 체크포인트 커밋한다. push/merge는 이 계획에 포함하지 않는다.

## 실행 전후 확인

- 구현 시작 시 작업 트리 상태를 확인하고 기존 사용자 변경을 보존한다. 문서 작성 단계에서는 제품 코드와 테스트를 수정하지 않는다.
- Task 1은 Linux에서 독립 검증 가능하다. Task 2의 kqueue 실행 검증은 별도 OS가 필요하고 Task 3의 Linux 작업과 검증 결과를 구분한다.
- 테스트 완료는 실제 실행 로그로만 기록한다. 아래 실행 기록과 미완료 플랫폼 검증을 함께 확인한다.
- 작업들은 Server/Poller/큐 계약을 공유하므로 사용자 승인에 따라 같은 세션에서 순차 구현했다.

## 실행 기록

- 브랜치: `feat/socket-event-poller`, 시작점 `ab7cbd3`.
- Task 1: Linux GCC에서 기존 enum/unsigned 조건식 경고를 재현하고 명시적 변환으로 수정. 송신 큐 및 만료 계산 테스트를 추가해 단위 실행 파일 4개 통과.
- Task 2/3: Linux에서 빌드 가능한 체크포인트로 묶어 커밋. 공통 Poller 테스트 5개와 기존 TCP 테스트 13개 통과. kqueue 소스는 작성했지만 macOS/FreeBSD 실제 실행 검증은 남아 있다.
- Task 4/5: 확장한 TCP 테스트 17개 및 Poller 5개가 strict C++98와 UBSan으로 통과. SIGTERM 종료 -15를 재현한 후 정상 종료 0으로 수정.
- 느린 수신 테스트는 약 4.8MB, 메시지 12000개의 순서·내용·중복을 검사한다. 환영 봇 메시지는 송신자별로 구분한다. 기존 파서의 단일 단어 뒤 공백 동작을 바꾸지 않도록 여러 단어로 구성한 테스트 데이터를 사용한다.
- Docker: Debian trixie-slim의 빌드/런타임 분리, UID/GID 10001, 인증·PING·JOIN·채널/개인 메시지 확인. `docker stop -t 3` 종료 코드 0 확인.
- 소켓 테스트의 초기 EPERM은 샌드박스 제한으로 확인되어 승인된 외부 실행으로 검증했다.
- 동시 작업으로 들어온 시작 배너와 실제 바인딩 포트 출력 변경은 보존하고 이번 커밋에는 포함하지 않았다.
- 독립 최종 검토에서 발견한 EOF/error 동시 알림의 입력 손실을 `server_event_test.cpp`로 재현하고 수정했다. 이 테스트는 미전송 큐가 확실히 남은 상태에서 종료·동일 fd 재사용 시 버퍼와 변경 목록 제거도 확인한다.
- 검토에서 빠진 항목으로 지적된 트래픽 수신 중 SIGINT 테스트를 추가했다. 수정 후 단위 실행 파일 4개, Server 이벤트 조합 테스트, TCP 테스트 18개가 Clang strict C++98 + UBSan으로 통과했다. Poller 계약 테스트 5개도 GCC와 Clang의 UBSan 실행에서 통과했다.
- 동시 변경을 제외한 커밋 스냅샷에서도 Clang + UBSan 및 Docker 빌드를 별도로 확인했다. kqueue 네이티브 검증 이외에 보류한 검토 지적은 없다.
- push/merge는 수행하지 않는다.
