# 동기식 로깅과 시작 배너 설계

## 목적과 선택

C++17 서버에 요청·연결·오류·예외를 추적할 수 있는 stdout 및 파일 로그와 픽셀 형태의 시작 배너를 추가한다. 사용자는 동기식으로 시작하는 방식을 선택했다. 설계·구현·검증은 하나의 PR로 제출한다.

검토한 방식은 동기식과 비동기식이다. 동기식은 순서와 종료 처리가 단순하지만 느린 출력이 이벤트 루프를 지연시킬 수 있다. 비동기식은 큐 용량·포화·종료 정책과 스레드가 추가되므로 후속 필요에 따라 검토한다.

## 구성

- spdlog v1.17.0의 헤더와 라이선스를 `third_party/spdlog`에 고정하여 기본 빌드에 네트워크 접근이 필요하지 않게 한다. spdlog 세부 타입은 `Logger.cpp` 안에 숨긴다.
- `RuntimeOptions`는 실행 인자를 파싱하며 로깅과 배너 설정을 전달한다.
- `Logger`는 동기식 stdout sink와 rotating-file sink, 레벨, 필드 escaping을 관리한다. main이 서버보다 먼저 초기화하고 서버 정리가 끝난 뒤 flush/종료한다. 로거가 초기화되지 않은 단위 테스트에서는 로그가 비활성 상태다.
- `BuildInfo`는 버전·Git revision·UTC 빌드 날짜·컴파일러·플랫폼 정보를 제공한다.
- `StartupBanner`는 stdout에 ASCII 픽셀 로고와 실행 정보를 한 번 출력한다. 파일에는 같은 실행 정보를 한 줄 이벤트로 남긴다.

## 실행 옵션

기존 `ircserv <port> <password>`를 지원한다. 선택 옵션은 앞 또는 두 위치 인자 뒤에 둘 수 있다. 포트 바로 다음 인자는 비밀번호로 소비하여 `-`로 시작하는 기존 비밀번호도 유지한다. 개발자 모드는 인증·프로토콜을 변경하지 않는다.

| 옵션 | 의미와 기본값 |
| --- | --- |
| `--help` | 사용법 출력 후 정상 종료; 로그 파일·소켓 생성 없음 |
| `--version` | 버전·revision·UTC 빌드 날짜 출력 후 정상 종료 |
| `--dev` | 개발자 모드, 기본 로그 레벨 DEBUG |
| `--log-level LEVEL` | trace/debug/info/warn/error/critical 중 선택; 기본 INFO, 명시값은 dev보다 우선 |
| `--log-file PATH` | `IRC_LOG_FILE` 또는 `logs/ircserv.log`; CLI 우선 |
| `--log-max-size BYTES` | 기본 10 MiB, 양수 |
| `--log-backups COUNT` | 기본 4개 보관 파일 + 활성 파일 1개; 1~100 |
| `--no-banner` | 배너만 생략; 시작 로그 유지 |
| `--no-color` | ANSI 색상 생략; 비 TTY 및 NO_COLOR 환경도 무색 |

알 수 없는 옵션·누락 값·잘못된 숫자는 실행을 거부한다. 오류 메시지에 입력 인자 전체나 비밀번호를 재출력하지 않는다. 로그 경로 등 배너의 문자열은 제어 문자를 escape하여 표시한다.

## 로그 계약

UTC 시각·레벨·pid·이벤트 이름과 `key="value"` 필드를 출력한다. 파일에는 ANSI 색상을 쓰지 않는다. 사용자 데이터는 포맷 문자열로 쓰지 않으며 제어 문자·비 ASCII 바이트·따옴표·역슬래시를 escape하고 필드 길이를 제한한다.

- INFO: 서버 시작·종료, 연결 수립·해제와 사유, 완성된 IRC 명령 수신(명령어·user ID·바이트 길이), 인증 완료.
- WARN: 인증 실패·프로토콜 오류 코드, 해석 불가능하거나 등록되지 않은 명령, 인증 만료·길이 제한 초과.
- ERROR/CRITICAL: accept/read/write/poller 등 실제 시스템 오류, 복구하거나 종료하는 경계의 예외. errno는 실패 직후 저장하며 작업명·fd와 함께 보존한다.
- DEBUG: recv/send 바이트 수, 송신 큐 추가 같은 상세 전송 상태. 송신 큐에 추가됐다는 사실과 실제 전송을 구분한다.
- 정상적인 EINTR/EAGAIN/EWOULDBLOCK은 오류로 기록하지 않는다. 시그널 핸들러는 플래그만 설정하고 로그는 정상 실행 흐름에서 기록한다.
- PASS 인자, JOIN/MODE 키, PRIVMSG/TOPIC/QUIT 등의 본문과 원시 패킷은 모든 레벨에서 기록하지 않는다. 기존 LOG_ON 원문 출력은 제거한다.
- 사용자 ID는 연결의 추적 키로 사용하고 fd도 보조 필드로 남긴다. 인증 완료는 미인증→인증 상태 전이에서 한 번만 기록한다. 명령 수신은 dispatch 성공 또는 업무 성공을 의미하지 않는다.

INFO 이상은 기록 후 flush하여 정상 요청 로그를 바로 볼 수 있게 한다. flush는 전원 장애까지 견디는 fsync 보장을 의미하지 않는다. 종료 시 전체 flush를 수행한다.

초기 로그 파일 생성/열기에 실패하면 stderr로 원인을 알리고 기동하지 않는다. 실행 중 sink 오류는 spdlog의 제한된 빈도의 stderr 진단을 사용하고, 다른 sink는 계속 처리한다. 시스템 호출 실패는 오류 코드를 담은 예외로 전달하고 처리 경계에서 한 번 기록한다. catch 후 복구되는 정리 오류도 별도로 기록한다.

## 배너·빌드 정보

픽셀 형태의 FT IRC 로고, 버전·revision·빌드 UTC·normal/developer 모드·수신 주소/포트·epoll/kqueue·로그 레벨/경로를 표시한다. 비밀번호는 출력하지 않는다. 색상은 TTY에서만 사용하며 배너를 끄는 옵션을 제공한다. 서비스가 listen 준비를 마친 뒤 배너와 시작 로그를 출력한다.

버전은 `VERSION` 파일의 초기값 `0.1.0`을 사용한다. Python 3 표준 라이브러리 스크립트가 `.build` 아래 메타데이터 헤더를 생성한다. 실제 소스/빌드 입력·버전·revision이 같으면 헤더를 갱신하지 않아 불필요한 재빌드를 피한다. Git이 없으면 revision은 unknown이며 명시적인 빌드 인자로 전달할 수 있다. SOURCE_DATE_EPOCH가 지정되면 재현 가능한 UTC 날짜를 사용한다.

## 빌드·Docker

spdlog는 전용 로깅 번역 단위에서 헤더 방식으로 사용한다. GNU make와 테스트가 동일한 헤더 경로·pthread 설정·메타데이터 생성을 사용한다. Python 3는 빌드 단계에 필요하며 Docker 런타임에는 추가하지 않는다.

Docker 빌드 컨텍스트에 의존성·VERSION·빌드 스크립트를 포함하고 `.git`은 제외한다. make docker-build는 revision을 build arg로 전달한다. 비특권 UID 10001이 쓸 수 있는 `/var/log/irc`를 준비하고 make docker-run은 named volume을 연결한다. 컨테이너가 삭제돼도 파일 로그는 유지한다. DOCKER_LOG_VOLUME 및 IRC_ARGS로 볼륨과 추가 옵션을 지정한다. --dev, --log-level 등 값에 공백이 없는 옵션은 IRC_ARGS로 전달하고 복잡한 인자는 직접 docker run을 사용한다.

## 검증

- 옵션 파싱: 기존 CLI·대시 비밀번호·dev/명시 레벨 우선순위·잘못된 값·help/version 무부작용.
- 로그: stdout/파일 동시 기록, 필터링, rotation 보관 개수, 제어 문자 escape, 초기 열기 실패 및 실행 중 파일 sink 실패 진단.
- 실제 TCP: 인증 성공·실패, JOIN/PRIVMSG, 수신·해제·프로토콜 오류·bind 예외·정상 시그널 종료, 비밀번호·대화 본문 비노출.
- 배너: 메타데이터 필드, non-TTY/NO_COLOR 무색 출력, no-banner 동작.
- 빌드 메타데이터: no-op 재빌드, 명시 version/revision, SOURCE_DATE_EPOCH, Git 없는 소스/Docker.
- 기존 단위·poller·TCP 회귀 테스트와 Clang/UBSan, Docker 로그 파일 지속성 검증. macOS/FreeBSD 네이티브 검증은 환경이 없으면 미검증으로 기록한다.
