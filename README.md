# ft_irc

C++17로 구현한 [IRC(Internet Relay Chat)](https://www.rfc-editor.org/rfc/rfc1459) 서버입니다. 여러 클라이언트가 서버에 접속해 채널에서 대화하거나 개인 메시지를 주고받을 수 있습니다. TCP 소켓과 Linux의 `epoll` 또는 macOS/FreeBSD의 `kqueue` 기반 이벤트 루프로 연결과 메시지 송수신을 처리합니다.

## 프로젝트 소개

42의 `ft_irc` 과제로 시작한 프로젝트이며, 현재는 과제 제출 조건에 구속되지 않고 C++17 기반 IRC 서버로 발전시키고 있습니다.

- 비밀번호 인증 및 닉네임·사용자 등록
- 채널 생성, 입장·퇴장 및 채널·개인 메시지 전송
- 채널 운영자의 초대, 강제 퇴장, 주제 및 모드 관리
- 비차단 소켓과 `epoll`/`kqueue`를 이용한 다중 클라이언트 처리

IRC의 주요 기능을 구현한 서버이며, 전체 IRC 표준이나 모든 확장 기능을 지원하지는 않습니다.

### I/O 멀티플렉싱과 이벤트 처리

I/O 멀티플렉싱은 여러 소켓의 입출력 준비 상태를 함께 기다리고, 준비된 소켓을 처리하는 방식입니다. 클라이언트마다 별도의 스레드를 만들지 않고도 하나의 이벤트 루프에서 여러 연결을 처리할 수 있습니다.

이 프로젝트는 Linux에서는 `epoll`, macOS/FreeBSD에서는 `kqueue`를 사용합니다. `Server`는 공통 `IEventPoller` 인터페이스로 소켓 이벤트를 받고, OS별 구현은 빌드 시 선택됩니다. 두 구현 모두 level-triggered 방식이며, 보낼 데이터가 있을 때만 쓰기 이벤트를 감시합니다. 소켓은 비차단 모드로 설정합니다. 인증 만료 시간은 Poller 외부의 공통 코드에서 단조 시계로 관리합니다.

## IRC 프로토콜 소개

IRC는 서버를 통해 실시간으로 텍스트 메시지를 주고받는 응용 계층 프로토콜입니다. 사용자는 닉네임으로 식별되며, `#general` 같은 채널에 모여 대화하거나 특정 닉네임으로 개인 메시지를 보냅니다.

클라이언트는 TCP 연결 위에서 텍스트 명령을 전송합니다. 표준 메시지는 `\r\n`(CRLF)으로 끝나며, 이 서버는 직접 입력하는 클라이언트를 위해 `\n`(LF)도 받습니다. 서버 응답은 CRLF를 유지합니다. 공백을 포함하는 마지막 인자는 `:`로 시작합니다.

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

## IRC 명령어 빠른 참조

[지원 명령어·예시·현재 제약](docs/irc-commands.md)은 터미널에서도 확인할 수 있습니다.

```sh
make irc-help
# FreeBSD에서는 gmake irc-help
```

빌드나 서버 실행 없이 문서를 출력합니다. 서버 실행 옵션은 `./ircserv --help`, 빌드·Docker 명령은 `make help`로 확인합니다.

## 빌드 방법

### 요구 환경

- Linux, macOS 또는 FreeBSD
- C++17을 지원하는 C++ 컴파일러와 표준 라이브러리 (`c++`)
- GNU make (Linux/macOS: `make`, FreeBSD: `gmake`)
- 빌드 정보 생성 및 테스트 실행용 Python 3

Linux에서는 `<sys/epoll.h>`, macOS/FreeBSD에서는 `<sys/event.h>`를 사용하며, 빌드가 현재 OS에 맞는 구현을 선택합니다.

표준 전환 후에는 기존 C++98 오브젝트가 재사용되지 않도록 `make re`로 다시 빌드합니다. Linux/macOS/FreeBSD별 실제 검증 환경은 아래 테스트 안내를 참고하세요.

### 빌드

저장소 루트에서 실행합니다.

```sh
make
```

FreeBSD에서는 GNU make를 설치한 뒤 아래의 `make` 명령을 `gmake`로 실행합니다.

빌드가 완료되면 루트에 `ircserv` 실행 파일이 생성됩니다. 로깅에는 저장소에 포함된 [spdlog 1.17.0](third_party/spdlog/README.irc.md)을 사용하며, 설정 파일 파서에는 [toml++ 3.4.0](third_party/tomlplusplus/README.irc.md)을 사용합니다. 둘 다 별도 설치나 빌드 중 네트워크 접근은 필요하지 않습니다.

| 명령 | 설명 |
| --- | --- |
| `make` | 서버 빌드 |
| `make linux` | Linux 호스트에서 epoll 서버 빌드 |
| `gmake bsd` | FreeBSD 호스트에서 kqueue 서버 빌드 (macOS에서는 `make bsd`) |
| `make clean` | 오브젝트 파일 삭제 |
| `make fclean` | 오브젝트 파일과 실행 파일 삭제 |
| `make re` | 전체 재빌드 |
| `make logon` / `make lre` | 빌드 / 전체 재빌드 후 `--dev` 사용 안내 (이전 명령 호환) |
| `make help` | 빌드·테스트·Docker 명령 안내 |

`linux`와 `bsd`는 실행 중인 OS를 확인하는 네이티브 빌드 타깃입니다. 다른 OS용 바이너리를 만드는 크로스 컴파일 타깃은 아닙니다. Linux 호스트에서 `make bsd`를 실행하면 안내 메시지와 함께 실패합니다.

### 테스트

```sh
make test-unit    # 저장소, 디스패처, 송신 큐, 인증 만료, 로깅·옵션·빌드 정보
make test-poller  # 실제 소켓으로 OS별 이벤트 계약 검증
make test        # 단위·TCP 통합·로깅/배너 통합 테스트
```

TCP 테스트에는 짧게 설정한 등록 제한 및 등록 후 PING/PONG·PASS 실패 제한 검증과 느린 수신자에 대한 송신 검증이 포함됩니다. C++17 전환은 Linux의 GCC 13.3.0, Clang 18.1.3 + UBSan 및 Debian 기반 Docker 이미지에서 검증했습니다. macOS/FreeBSD의 C++17 네이티브 빌드와 kqueue 실행 검증은 남아 있습니다.

### Docker로 빌드·실행 (Linux 컨테이너)

```sh
make docker-build
IRC_PASSWORD=secret make docker-run
make docker-logs
make docker-stop
```

이미지는 Debian 기반이며 Linux epoll 구현을 사용합니다. 컴파일러는 빌드 단계에만 포함하고 실행은 비특권 사용자로 수행합니다. Docker가 실행 중이어야 하며, `docker-run`은 `docker-build`로 만든 이미지를 사용합니다. 소스를 수정했다면 이미지를 다시 빌드합니다.

포트와 비밀번호는 기존 CLI 인자로 전달하며, 비밀번호를 이미지에 저장하지 않습니다. `IRC_PASSWORD`가 비어 있으면 컨테이너를 시작하지 않습니다. 위 예시는 호스트의 `127.0.0.1:6667`에서 접속할 수 있습니다.

필요한 값은 make 변수로 변경할 수 있습니다.

| 변수 | 기본값 | 설명 |
| --- | --- | --- |
| `DOCKER` | `docker` | 컨테이너 CLI |
| `DOCKER_IMAGE` | `ft-irc:local` | 빌드·실행할 이미지 이름 |
| `DOCKER_CONTAINER` | `ft-irc` | 실행·로그 조회·중지할 컨테이너 이름 |
| `DOCKER_LOG_VOLUME` | `ft-irc-logs` | 재시작 후에도 보존할 로그 볼륨 |
| `IRC_ARGS` | 없음 | 추가 실행 옵션, 예: `--dev --no-banner` (공백으로 분리) |
| `DOCKER_BIND` | `127.0.0.1` | 호스트에서 접속을 받을 IP (`0.0.0.0`이면 외부 접속 허용) |
| `HOST_PORT` | `6667` | 호스트에서 접속할 포트 |
| `IRC_PORT` | `6667` | 컨테이너 내부 서버 포트 |
| `IRC_PASSWORD` | 없음, 필수 | 서버 접속 비밀번호 (환경 변수로 전달 가능) |

```sh
IRC_PASSWORD=secret make docker-run HOST_PORT=16667 DOCKER_CONTAINER=irc-dev
make docker-logs DOCKER_CONTAINER=irc-dev
make docker-stop DOCKER_CONTAINER=irc-dev
```

`docker-stop`의 SIGTERM은 정상 종료로 처리합니다. 컨테이너는 `--rm`으로 실행되어 종료 시 자동 삭제되며, 같은 `docker-run` 명령으로 다시 시작할 수 있습니다. 컨테이너 이름을 변경했다면 로그 조회와 중지에도 같은 이름을 지정합니다.

로그 파일은 컨테이너의 `/var/log/irc/ircserv.log`에 기록합니다. `make docker-run`은 이 디렉터리에 이름 있는 볼륨을 연결하므로 컨테이너를 중지·재생성해도 파일이 남습니다. 서버를 여러 개 띄울 때는 각각 다른 `DOCKER_LOG_VOLUME`을 지정하세요. 직접 `docker run`을 사용한다면 로그를 보존할 볼륨을 연결해야 합니다.

```sh
IRC_PASSWORD=secret IRC_ARGS='--dev --no-banner' make docker-run
```

## 사용법

### 1. 서버 실행

```sh
./ircserv <port> <password>
```

예를 들어 포트 `6667`, 비밀번호 `secret`으로 실행하려면 다음과 같이 입력합니다.

```sh
./ircserv 6667 secret
```

`port`는 서버가 연결을 기다릴 TCP 포트이고, `password`는 클라이언트 접속 시 사용할 서버 비밀번호입니다. 서버는 모든 IPv4 인터페이스에서 연결을 받습니다. 종료하려면 서버 터미널에서 `Ctrl+C`를 누릅니다. SIGTERM으로도 정상 종료할 수 있습니다.

### 설정 파일과 연결 정책

`ircserv.toml`을 실행 작업 디렉터리에서 자동으로 읽습니다. 파일이 없거나 일부 항목을 생략하면 `Config.hpp`의 기본값을 사용합니다. `--config PATH`로 명시한 파일은 반드시 존재해야 합니다. 파일이 있지만 문법·타입·범위가 잘못됐거나 알 수 없는 항목이 있으면 시작을 거부합니다. 설정은 재시작 시 적용합니다.

```sh
cp ircserv.example.toml ircserv.toml
./ircserv 6667 secret
./ircserv 6667 secret --config /etc/irc/ircserv.toml --registration-timeout 180
```

우선순위는 **기본값 → TOML 파일 → CLI 옵션**입니다. 기존 `IRC_LOG_FILE` 환경 변수는 기본 로그 경로를 제공하며 파일/CLI가 덮어쓸 수 있습니다. 상대 로그 경로는 설정 파일의 위치가 아닌 **프로세스 작업 디렉터리** 기준입니다. 포트와 서버 비밀번호는 기존 위치 인자로 전달합니다. 실제 `ircserv.toml`은 Git과 Docker 빌드 컨텍스트에 포함되지 않습니다.

```toml
[connection]
registration_timeout = 120
ping_interval = 120
pong_timeout = 60
max_pass_failures = 3
ip_max_pass_failures = 10
pass_failure_window = 60
ip_ban_time = 300
```

| 설정 / CLI 옵션 | 기본값 | 동작 |
| --- | --- | --- |
| `registration_timeout` / `--registration-timeout` | 120초 | TCP 접속 후 등록 완료까지의 제한; 입력으로 연장하지 않음 |
| `ping_interval` / `--ping-interval` | 120초 | 등록 후 완성된 명령 수신이 없으면 서버가 PING 전송 |
| `pong_timeout` / `--pong-timeout` | 60초 | 해당 토큰의 PONG을 기다리는 시간; 다른 명령이나 잘못된 토큰은 연장하지 않음 |
| `max_pass_failures` / `--max-pass-failures` | 3회 | 연결당 비밀번호 불일치 누적 시 오류 응답 후 종료 |
| `ip_max_pass_failures` / `--ip-max-pass-failures` | 10회 | 동일 IP에서 재접속을 포함해 실패 횟수 집계 |
| `pass_failure_window` / `--pass-failure-window` | 60초 | IP 실패 횟수를 집계하는 이동 시간 창 |
| `ip_ban_time` / `--ip-ban-time` | 300초 | IP 실패 한도 도달 시 신규 연결 차단 기간 |

시간은 정수 초(1~86400), 횟수는 1~1000을 받습니다. 서버의 PING은 `PING :token` 형식이며, `PONG token`, `PONG :token`, `PONG server :token`으로 응답할 수 있습니다. PONG 제한은 PING을 송신 큐에 넣은 시점부터 시작하므로 출력이 정체된 연결도 만료될 수 있습니다.

IP 차단은 이미 등록된 정상 사용자를 끊지 않습니다. 서버 비밀번호가 틀린 PASS만 집계하며 누락 인자나 이미 PASS를 통과한 연결의 중복 PASS는 집계하지 않습니다. 차단 상태는 메모리에만 유지되어 서버 재시작 시 초기화됩니다. 공유 IP/NAT에서는 여러 사용자의 실패가 합산되므로 운영 환경에 맞게 조절하세요. 기본값은 RFC 강제값이 아닌 프로젝트 운영 정책입니다.

로깅은 `[logging]`의 `level`, `file`, `max_file_bytes`, `backups`, 실행 화면은 `[runtime]`의 `developer`, `banner`, `color`로 설정합니다. 전체 예제는 [ircserv.example.toml](ircserv.example.toml)을 참고하세요. 파일에 명시한 로그 레벨도 `--dev`의 기본 DEBUG보다 우선하며, CLI `--log-level`로 다시 덮어쓸 수 있습니다.

Docker에서는 설정 파일을 읽기 전용으로 연결합니다. 파일 로그를 기존 볼륨에 보존하려면 `[logging] file`을 `/var/log/irc/ircserv.log`로 설정하세요.

```sh
docker run --rm --name ft-irc -p 127.0.0.1:6667:6667 \
  --mount "type=bind,src=$(pwd)/ircserv.toml,dst=/etc/irc/ircserv.toml,readonly" \
  -v ft-irc-logs:/var/log/irc \
  ft-irc:local 6667 secret --config /etc/irc/ircserv.toml
```

### 실행 옵션과 로그

시작 시 픽셀 아트와 버전, Git 리비전, UTC 빌드 시각, 실행 모드, 포트, Poller, 로그 경로를 표시합니다. 배너는 소켓 준비가 끝난 뒤 stdout에만 출력합니다.

```sh
./ircserv --help
./ircserv --version
./ircserv 6667 secret --dev
./ircserv 6667 secret --log-level warn --log-file logs/production.log --no-banner
```

| 옵션 | 동작 / 기본값 |
| --- | --- |
| `--help`, `-h` / `--version` | 도움말 / 빌드 정보만 출력하고 종료 (로그 파일·소켓 생성 없음) |
| `--dev` | 개발자 모드, 기본 로그 레벨 `debug` |
| `--log-level LEVEL` | `trace`, `debug`, `info`, `warn`, `error`, `critical`; 기본 `info`, `--dev`보다 우선 |
| `--log-file PATH` | `IRC_LOG_FILE` 환경 변수 또는 `logs/ircserv.log`; 옵션이 환경 변수보다 우선 |
| `--log-max-size BYTES` | 파일 회전 기준, 기본 10 MiB (`10485760`) |
| `--log-backups COUNT` | 보관할 이전 파일 수, 기본 4 (현재 파일 포함 총 5개), 범위 1~100 |
| `--no-banner` | 시작 아트와 요약 숨김 |
| `--no-color` | ANSI 색상 제거; `NO_COLOR` 환경 변수나 비 TTY 출력에서도 색상 없음 |

옵션은 `<port> <password>` 앞이나 뒤에 둘 수 있습니다. 포트 바로 다음 값은 `-`로 시작해도 비밀번호로 처리합니다. 개발자 모드는 로그 상세도를 바꾸며 인증·프로토콜 동작은 바꾸지 않습니다.

로그는 **동기식**으로 stdout과 회전 파일에 함께 기록합니다. 느린 출력 장치에서는 이벤트 루프도 기다릴 수 있습니다. UTC 시각, 레벨, PID와 `event="..."` 필드로 시작·종료, 연결, 요청 명령, 인증, 프로토콜 오류, 소켓 오류와 예외를 추적합니다. `debug`는 송수신 바이트 수와 큐 정보를 더합니다. 현재 `trace` 전용 이벤트는 없으며 `debug` 이상의 기록을 모두 포함합니다.

비밀번호, 채널 키, 메시지 본문과 원시 송수신 데이터는 기록하지 않습니다. 필드의 제어 문자와 비 ASCII 바이트는 `\xHH`로 이스케이프하고 길이를 제한합니다. 기존 `LOG_ON` 원문 출력은 제거했습니다. `info` 이상은 즉시 flush하고 정상 종료 시 남은 로그를 flush하지만, 정전까지 보장하는 `fsync`는 수행하지 않습니다. 로그 파일을 처음 열지 못하면 시작을 거부하고 stderr로 알립니다. 실행 중 sink 오류는 spdlog의 제한된 stderr 진단으로 알리며 정상 출력 경로와 서버 처리를 계속합니다.

버전은 `VERSION` 파일에서 관리합니다. 빌드 시 Git 리비전과 수정 여부(`-dirty`)를 포함하며, Git 정보가 없는 소스 배포본은 `unknown`을 사용합니다. 배포 빌드는 `make VERSION=0.1.0 REVISION=<revision>`으로 지정할 수 있고, `SOURCE_DATE_EPOCH` 환경 변수로 UTC 빌드 시각을 고정할 수 있습니다. 변경 없는 빌드에서는 시각과 생성 헤더를 유지합니다. `make docker-build`도 버전과 리비전을 이미지 빌드에 전달합니다.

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

다른 컴퓨터에서 접속할 때는 서버 주소를 실행 중인 컴퓨터의 IP로 바꿉니다. 이 구현은 접속 후 **기본 120초 안에 인증과 사용자 등록을 완료하지 않으면** 연결을 종료합니다.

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

위 `/` 명령은 클라이언트 입력 형식입니다. 서버에 TCP로 직접 명령을 보낼 때는 `/` 없이 다음과 같은 IRC 메시지를 사용하고, **각 줄 끝에 CRLF 또는 LF를 붙입니다**. `nc localhost 6667`로 접속한 뒤 아래 명령을 한 줄씩 입력하고 Enter를 누르면 됩니다.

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

서버 시작 시 [main.cpp](srcs/main.cpp)에서 Repository, MessageSender, ChatService, IrcMessageParser와 명령 객체를 생성하고 의존성을 연결합니다. `commands.Register("JOIN", join)`처럼 명령 이름과 객체를 등록한 뒤 `server.RunServer()`로 이벤트 루프를 시작합니다. 등록 시에는 명령을 실행하지 않습니다.

클라이언트가 `JOIN #general\r\n`을 보내면 다음 순서로 처리됩니다.

```text
Server::waitEvent()                  읽기 이벤트 수신
  → Server::handleRead()             소켓 데이터를 버퍼에 누적하고 LF/CRLF 단위로 분리
  → Server::executeCommand()         소켓에 연결된 사용자 ID와 메시지 전달
  → IMessageParser::Parse()          명령 이름·인자·trailing을 소유 값 Message로 파싱
  → CommandDispatcher::Dispatch()    사용자 ID와 Message를 담은 CommandContext 전달
  → JoinCommand::Execute()           Protocol::DecodeJoin()으로 JoinRequest 생성
  → ChatService::Join()              입장 조건 확인, 채널 참여 및 알림 처리
```

**명령 객체를 실제 호출하는 지점은 [CommandDispatcher.cpp](srcs/Command/CommandDispatcher.cpp)의 `it->second->Execute(context)`입니다.** `ICommand*`가 가리키는 객체에 따라 `JoinCommand`, `PrivmsgCommand` 등의 `Execute()`가 호출됩니다. 등록되지 않은 명령은 `Dispatch()`가 `false`를 반환하며, 현재 서버는 별도의 오류 응답을 보내지 않습니다.

[JoinCommand](srcs/Command/JOIN/JOIN.cpp)는 서버가 확인한 사용자 ID와 해석된 `JoinRequest`를 `ChatService`에 전달합니다. 메시지의 prefix는 사용자 신원으로 사용하지 않습니다. 서비스는 주입받은 `UserRepository`와 `ChannelRepository`로 상태를 조회·변경하고, `MessageSender`로 응답을 보냅니다.

```text
ChatService
  → MessageSender::SendToUser() / SendToUsers()
  → SocketMessageSender             사용자 ID를 소켓 FD로 찾고 CRLF 추가
  → OutgoingMessageQueue            송신 버퍼에 저장하고 쓰기 감시가 필요한 소켓 기록
  → Server::waitEvent()              Poller에 변경 사항을 반영하고 쓰기 이벤트 수신
  → Server::handleWrite()            소켓에 실제 전송, 남은 데이터는 버퍼에 유지
```

`MessageSender`의 성공은 송신 큐에 추가됐다는 의미이며, 실제 전송은 이벤트 루프에서 수행합니다. 공통 메시지 파싱은 [IrcMessageParser](srcs/Protocol/IrcMessageParser.cpp)가, 명령별 인자 해석은 [CommandParser](srcs/Protocol/CommandParser.cpp)와 [ModeParser](srcs/Protocol/ModeParser.cpp)가 담당합니다. 파서는 저장소 조회나 응답 전송을 하지 않습니다. `ChatService`는 요청에 담긴 진단 정보를 기존 순서대로 확인하고, 권한·채널 상태 검사와 상태 변경을 수행합니다.

새 명령을 추가할 때는 필요한 요청 타입과 순수 해석 함수를 정의하고, 해당 `ICommand` 구현을 디스패처에 등록합니다. 공통 IRC 문법을 확장하지 않는 한 `IrcMessageParser`를 수정할 필요가 없습니다. `MODE`는 순서 있는 `ModeOperation` 목록을 사용하며, 범용 AST나 방문자 프레임워크는 사용하지 않습니다. 현재 지원하는 단일 부호 문법을 유지하므로 `+ik`는 지원하지만 `+i-k`는 지원하지 않습니다.

`Message`는 문자열을 소유하며 복사·이동할 수 있습니다. `CommandContext`의 메시지 참조는 동기 명령 실행 동안만 유효합니다. trailing의 선행 `:`와 후행 공백을 보존하며, 빈 trailing(`:`)과 trailing 없음은 구분합니다.

## 프로젝트 구조

```text
includes/                    Repository·MessageSender·ICommand 인터페이스 및 공용 헤더
srcs/
  main.cpp                   객체 생성, 의존성 연결, 명령 등록 및 서버 시작
  Repository/                공개 인터페이스 뒤에 숨긴 메모리 저장소 구현체
  Service/                   ChatService의 IRC 동작 규칙·상태 변경·응답 생성
  Command/                   CommandDispatcher와 명령별 ICommand 구현체
  Protocol/                  IRC 한 줄 파서와 명령별 요청 해석 함수
  Server/                    소켓, 공통 이벤트 루프, 인증 만료, 송신 큐 및 SocketMessageSender
    Poller/                  Linux epoll / macOS·FreeBSD kqueue 구현
third_party/spdlog/           고정 버전 로깅 라이브러리와 라이선스
third_party/tomlplusplus/     고정 버전 TOML 파서와 라이선스
ircserv.example.toml          연결 정책·로깅·실행 설정 예제
scripts/                     빌드 메타데이터 생성
tests/                       단위·TCP 통합·로깅/배너 테스트
docs/superpowers/            리팩터링 설계·구현 계획과 검증 기록
documents/                   과제 명세 및 평가 문서
```

사용자 정보는 `UserRepository`, 채널 정보와 참여 관계는 `ChannelRepository`에서 관리합니다. 각 채널은 `map<userId, ChannelMember>`에 참여자와 운영자 권한을 함께 저장하며, 사용자 객체에는 별도의 채널 목록을 두지 않습니다.

과제 요구사항은 [한국어 명세](documents/ko.subject.pdf)와 [영어 명세](documents/en.subject.pdf)에서 확인할 수 있습니다.

## TODO

- [x] TOML 설정과 연결 정책 — 등록 제한 120초, 독립 PING/PONG 제한, 반복 PASS 실패 제한 ([설계](docs/superpowers/specs/2026-12-03-connection-policy-design.md), 완료: 2026-12-03)

- [x] C++17 최소 전환 — 빌드·테스트 기준과 소유 포인터 변경, Linux·Docker 검증 ([설계](docs/superpowers/specs/2026-12-02-cpp17-migration-design.md), 완료: 2026-12-02)
- [x] 로깅·시작 배너 — spdlog 동기식 stdout·회전 파일, 요청·오류·예외 로그, 빌드 정보와 실행 옵션 ([설계](docs/superpowers/specs/2026-12-02-logging-banner-design.md), 완료: 2026-12-03)
- [ ] 소켓 자원 관리 개선 — 소유 객체의 수명에 따라 소켓을 자동으로 닫아 예외 경로의 정리 단순화
- [ ] 시간 타입 정리 — 인증 만료 계산에 `std::chrono`의 단조 시계와 시간·기간 타입 적용
- [ ] 인터페이스 명확화 — `override`, `= delete`, `nullptr`로 재정의·복사·널 포인터 의도 표현
- [ ] 조회 결과 표현 개선 — 필요한 Repository 조회에서 `-1`·빈 문자열 대신 `std::optional` 도입 검토
- [x] 파서 계층 분리 및 추상화 — 주입 가능한 IRC 파서, 명령별 요청 타입과 순수 해석 함수 ([설계](docs/superpowers/specs/2026-12-03-parser-abstraction-design.md), 완료: 2026-12-04)
- [x] Linux epoll 지원 — 소켓 이벤트 인터페이스 및 kqueue/epoll 구현 분리 (완료: 2026-12-02)
- [ ] 채널 영속화 — 채널 설정·토픽 등 재시작 후 복원할 데이터와 저장 방식 정의
- [x] 컨테이너 이미지 제공 — Linux Dockerfile 및 실행 가이드 추가 (완료: 2026-12-02)
- [ ] IRC 명령 및 응답 메시지 확장 — 미지원 명령과 누락된 오류 응답 추가
- [x] Makefile 개선 — Linux·BSD 빌드 및 Docker 빌드·실행·로그·중지 타깃과 도움말 추가 (완료: 2026-12-02)
- [ ] 테스트용 CLI 클라이언트 제공 — `make client`로 대화형 콘솔을 실행해 서버에 접속하고, 입력한 IRC 명령을 전송하며 서버 응답을 실시간으로 확인
