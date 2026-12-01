# ft_irc

C++98로 구현한 IRC(Internet Relay Chat) 서버입니다. 여러 클라이언트가 서버에 접속해 채널에서 대화하거나 개인 메시지를 주고받을 수 있습니다. TCP 소켓과 `kqueue` 기반 이벤트 루프로 연결과 메시지 송수신을 처리합니다.

## 프로젝트 소개

42의 `ft_irc` 과제로, 네트워크 통신과 IRC 명령어 처리를 직접 구현하는 프로젝트입니다.

- 비밀번호 인증 및 닉네임·사용자 등록
- 채널 생성, 입장·퇴장 및 채널·개인 메시지 전송
- 채널 운영자의 초대, 강제 퇴장, 주제 및 모드 관리
- 비차단 소켓과 `kqueue`를 이용한 다중 클라이언트 처리

IRC의 주요 기능을 구현한 서버이며, 전체 IRC 표준이나 모든 확장 기능을 지원하지는 않습니다.

### I/O 멀티플렉싱과 kqueue

I/O 멀티플렉싱은 여러 소켓의 입출력 준비 상태를 함께 기다리고, 준비된 소켓을 처리하는 방식입니다. 클라이언트마다 별도의 스레드를 만들지 않고도 하나의 이벤트 루프에서 여러 연결을 처리할 수 있습니다.

이 프로젝트는 macOS·BSD 계열의 이벤트 알림 API인 `kqueue`를 사용합니다. `kevent()`로 관심 이벤트를 등록하고 발생한 이벤트를 받아, 새 연결은 수락하고 읽기·쓰기 준비가 된 소켓은 메시지를 수신·전송합니다. 소켓은 비차단 모드로 설정해 한 연결의 입출력 대기가 다른 연결의 처리를 막지 않도록 합니다.

## IRC 프로토콜 소개

IRC는 서버를 통해 실시간으로 텍스트 메시지를 주고받는 응용 계층 프로토콜입니다. 사용자는 닉네임으로 식별되며, `#general` 같은 채널에 모여 대화하거나 특정 닉네임으로 개인 메시지를 보냅니다.

클라이언트는 TCP 연결 위에서 텍스트 명령을 전송합니다. 각 메시지는 `\r\n`(CRLF)으로 끝나며, 공백을 포함하는 마지막 인자는 `:`로 시작합니다.

```text
PRIVMSG #general :Hello everyone!
```

위 명령은 `#general` 채널에 `Hello everyone!`을 전송합니다. 코드 블록에는 줄 끝의 CRLF를 생략했습니다.

기본적인 접속·대화 흐름은 다음과 같습니다.

```text
서버 접속 → PASS → NICK / USER → JOIN → PRIVMSG → PART / QUIT
```

| 명령어 | 역할 |
| --- | --- |
| `PASS` | 서버 비밀번호 전달 |
| `NICK`, `USER` | 닉네임과 사용자 정보 등록 |
| `JOIN`, `PART` | 채널 입장·퇴장 |
| `PRIVMSG` | 채널 또는 사용자에게 메시지 전송 |
| `TOPIC` | 채널 주제 조회·변경 |
| `INVITE`, `KICK` | 사용자 초대·강제 퇴장 |
| `MODE` | 채널 모드 조회·변경 |
| `PING` | 연결 확인 요청 (`PONG` 응답) |
| `QUIT` | 서버 연결 종료 |

`CAP`에는 기본 응답만 제공하며, `NOTICE`와 사용자 모드 변경은 구현되어 있지 않습니다.

## 빌드 방법

### 요구 환경

- `kqueue`와 `<sys/event.h>`를 제공하는 macOS 또는 BSD 계열 환경
- C++98을 지원하는 C++ 컴파일러 (`c++`)
- `make`

현재 코드는 `kqueue`에 의존하므로 Linux에서는 그대로 빌드할 수 없습니다.

### 빌드

저장소 루트에서 실행합니다.

```sh
make
```

빌드가 완료되면 루트에 `ircserv` 실행 파일이 생성됩니다. 별도의 외부 라이브러리는 필요하지 않습니다.

| 명령 | 설명 |
| --- | --- |
| `make` | 서버 빌드 |
| `make clean` | 오브젝트 파일 삭제 |
| `make fclean` | 오브젝트 파일과 실행 파일 삭제 |
| `make re` | 전체 재빌드 |
| `make lre` | 송수신 로그를 활성화해 전체 재빌드 |

## 사용법

### 1. 서버 실행

```sh
./ircserv <port> <password>
```

예를 들어 포트 `6667`, 비밀번호 `secret`으로 실행하려면 다음과 같이 입력합니다.

```sh
./ircserv 6667 secret
```

`port`는 서버가 연결을 기다릴 TCP 포트이고, `password`는 클라이언트 접속 시 사용할 서버 비밀번호입니다. 서버는 모든 IPv4 인터페이스에서 연결을 받습니다. 종료하려면 서버 터미널에서 `Ctrl+C`를 누릅니다.

### 2. 클라이언트 접속

IRC 클라이언트의 서버 연결 설정에 다음 값을 입력합니다.

| 항목 | 로컬 실행 예시 |
| --- | --- |
| 서버 주소 | `127.0.0.1` |
| 포트 | `6667` |
| 서버 비밀번호 | `secret` |
| 닉네임 | `alice` |
| 사용자 이름 | `alice` |
| TLS/SSL | 사용 안 함 |

다른 컴퓨터에서 접속할 때는 서버 주소를 실행 중인 컴퓨터의 IP로 바꿉니다. 이 구현은 접속 후 **10초 안에 인증과 사용자 등록을 완료하지 않으면** 연결을 종료합니다.

### 3. 채널에서 대화

접속한 IRC 클라이언트의 입력창에서 채널에 입장합니다.

```text
/join #general
```

두 번째 클라이언트는 `bob`처럼 다른 닉네임으로 접속한 뒤 같은 채널에 입장합니다. 채널 입력창에 메시지를 입력하면 다른 참여자에게 전달됩니다. 일반적인 클라이언트에서는 다음 명령으로 개인 메시지를 보내거나 채널에서 나갈 수 있습니다.

```text
/msg bob Hello Bob!
/part #general
/quit
```

위 `/` 명령은 클라이언트 입력 형식입니다. 서버에 TCP로 직접 명령을 보낼 때는 `/` 없이 다음과 같은 IRC 메시지를 사용하고, **각 줄 끝에 CRLF를 붙여야 합니다**.

```text
PASS secret
NICK alice
USER alice 0 * :Alice
JOIN #general
PRIVMSG #general :Hello everyone!
PRIVMSG bob :Hello Bob!
PART #general
QUIT :Goodbye
```

개인 메시지를 받는 `bob`은 서버에 접속해 있어야 합니다.

### 4. 채널 관리

채널 운영자는 다음과 같이 채널을 관리할 수 있습니다. 아래는 서버에 전달되는 IRC 명령 형식입니다.

```text
TOPIC #general :Welcome to general
MODE #general +i
INVITE bob #general
MODE #general +o bob
KICK #general bob :Please follow the rules
```

| 채널 모드 | 의미 | 설정 예시 |
| --- | --- | --- |
| `i` | 초대받은 사용자만 입장 | `MODE #general +i` |
| `t` | 운영자만 주제 변경 | `MODE #general +t` |
| `k` | 입장 비밀번호 설정 | `MODE #general +k channelpass` |
| `o` | 사용자에게 운영자 권한 부여 | `MODE #general +o bob` |
| `l` | 최대 참여 인원 설정 | `MODE #general +l 10` |

모드를 해제할 때는 `+` 대신 `-`를 사용합니다. 비밀번호가 있는 채널은 `JOIN #general channelpass`로 입장합니다.

## 명령 실행 흐름

서버 시작 시 [main.cpp](srcs/main.cpp)에서 Repository, MessageSender, ChatService와 명령 객체를 생성하고 의존성을 연결합니다. `commands.Register("JOIN", join)`처럼 명령 이름과 객체를 등록한 뒤 `server.RunServer()`로 이벤트 루프를 시작합니다. 등록 시에는 명령을 실행하지 않습니다.

클라이언트가 `JOIN #general\r\n`을 보내면 다음 순서로 처리됩니다.

```text
Server::waitEvent()                  읽기 이벤트 수신
  → Server::handleRead()             소켓 데이터를 버퍼에 누적하고 CRLF 단위로 분리
  → Server::executeCommand()         소켓에 연결된 사용자 ID와 메시지 전달
  → Message::ParseMessage()          명령 이름·인자·trailing 파싱
  → CommandDispatcher::Dispatch()    "JOIN"에 등록된 ICommand 객체 조회
  → JoinCommand::Execute()           가상 함수 호출로 명령 실행
  → ChatService::Join()              입장 조건 확인, 채널 참여 및 알림 처리
```

**명령 객체를 실제 호출하는 지점은 [CommandDispatcher.cpp](srcs/Command/CommandDispatcher.cpp)의 `it->second->Execute(message)`입니다.** `ICommand*`가 가리키는 객체에 따라 `JoinCommand`, `PrivmsgCommand` 등의 `Execute()`가 호출됩니다. 등록되지 않은 명령은 `Dispatch()`가 `false`를 반환하며, 현재 서버는 별도의 오류 응답을 보내지 않습니다.

[JoinCommand](srcs/Command/JOIN/JOIN.cpp)는 메시지에서 사용자 ID와 인자를 꺼내 `ChatService`에 전달합니다. 서비스는 주입받은 `UserRepository`와 `ChannelRepository`로 상태를 조회·변경하고, `MessageSender`로 응답을 보냅니다.

```text
ChatService
  → MessageSender::SendToUser() / SendToUsers()
  → SocketMessageSender             사용자 ID를 소켓 FD로 찾고 CRLF 추가
  → OutgoingMessageQueue            송신 버퍼에 저장하고 쓰기 이벤트 등록 예약
  → Server::waitEvent()              kevent()에 변경 사항을 반영하고 쓰기 이벤트 수신
  → Server::handleWrite()            소켓에 실제 전송, 남은 데이터는 버퍼에 유지
```

`MessageSender`의 성공은 송신 큐에 추가됐다는 의미이며, 실제 전송은 이벤트 루프에서 수행합니다. 현재 공통 메시지 파싱은 [Message::ParseMessage()](srcs/Server/Message/Message.cpp)가, `JOIN`의 채널 목록 분리나 `MODE`의 옵션 해석 같은 명령별 인자 처리는 `ChatService`가 담당합니다.

## 프로젝트 구조

```text
includes/                    Repository·MessageSender·ICommand 인터페이스 및 공용 헤더
srcs/
  main.cpp                   객체 생성, 의존성 연결, 명령 등록 및 서버 시작
  Repository/                공개 인터페이스 뒤에 숨긴 메모리 저장소 구현체
  Service/                   ChatService의 IRC 동작 규칙·상태 변경·응답 생성
  Command/                   CommandDispatcher와 명령별 ICommand 구현체
  Server/                    소켓, kqueue 이벤트 루프, 송신 큐 및 SocketMessageSender
    Message/                 IRC 메시지 데이터와 공통 파싱 로직
tests/                       저장소·전송·디스패처 단위 테스트 및 TCP 통합 테스트
docs/superpowers/            리팩터링 설계·구현 계획과 검증 기록
documents/                   과제 명세 및 평가 문서
```

사용자 정보는 `UserRepository`, 채널 정보와 참여 관계는 `ChannelRepository`에서 관리합니다. 각 채널은 `map<userId, ChannelMember>`에 참여자와 운영자 권한을 함께 저장하며, 사용자 객체에는 별도의 채널 목록을 두지 않습니다.

과제 요구사항은 [한국어 명세](documents/ko.subject.pdf)와 [영어 명세](documents/en.subject.pdf)에서 확인할 수 있습니다.

## TODO

- [ ] 파서 계층 분리 및 추상화 — IRC 메시지 파싱과 명령별 인자 해석의 책임 정리
- [ ] Linux epoll 지원 — 이벤트 처리 인터페이스를 도입하고 kqueue/epoll 구현 분리
- [ ] 채널 영속화 — 채널 설정·토픽 등 재시작 후 복원할 데이터와 저장 방식 정의
- [ ] 컨테이너 이미지 제공 — Linux 지원 후 Dockerfile 및 실행 가이드 추가
- [ ] IRC 명령 및 응답 메시지 확장 — 미지원 명령과 누락된 오류 응답 추가
- [ ] Makefile 개선 및 테스트용 CLI 클라이언트 제공 — `make client`로 대화형 콘솔을 실행해 서버에 접속하고, 입력한 IRC 명령을 전송하며 서버 응답을 실시간으로 확인
