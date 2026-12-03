# 연결 정책과 TOML 설정

## 확정된 요구사항

- 사용자의 요청대로 `/home/hcho3/IRC`에서 `feat/connection-policy` 브랜치로 작업한다. 최신 origin/main(01883ad)을 기반으로 하며 기존 Constant.hpp의 사용자 수정(120초)을 기능에 반영한다.
- 등록 제한은 기본 120초이며 TOML 파일과 CLI로 조절한다. 등록 이후 연결 생존 확인과는 독립적이다.
- 설정 파일이 없으면 C++ 기본값을 사용한다. 기본값은 Config 타입에 모으고 Constant.hpp에는 프로토콜/내부 구현 상수만 둔다.
- 기존 위치 인자 `<port> <password>` 및 로깅 옵션을 유지한다.

## 구성과 설정 우선순위

TOML을 선택한다. 단순한 섹션/명시 타입이 운영 설정에 맞고 C++17용 toml++ v3.4.0을 고정해 파서를 직접 만들지 않는다. YAML도 가능하지만 이번 구조에는 추가 표현력이 필요하지 않다. 헤더/라이선스를 저장소에 포함하여 빌드 중 네트워크를 사용하지 않는다.

`Config.hpp`는 ConnectionConfig와 AppConfig 기본값을 정의한다. `Config.cpp`만 toml++에 의존한다. RuntimeOptions는 파일 선택과 CLI 우선순위를 담당하고 Server는 필요한 ConnectionConfig만 전달받는다.

- 자동 탐색: 실행 작업 디렉터리의 `ircserv.toml`. 없음은 정상이다.
- 명시 선택: `--config PATH`; 명시한 파일이 없거나 읽을 수 없으면 실패한다.
- 우선순위: 기본값(기존 IRC_LOG_FILE 환경 변수 포함) → TOML → CLI. 명시한 log level은 dev 기본 DEBUG보다 우선한다.
- 읽은 파일의 구문 오류, 알 수 없는 키/섹션, 타입/범위 오류는 시작 전에 실패한다. 설정 값이나 파일 원문은 진단에 출력하지 않는다.
- `--help`/`--version`은 파일을 읽거나 로그/소켓을 만들지 않는다. 포트 다음 값은 항상 비밀번호로 소비한다.
- 시간은 정수 초, 1~86400. 실패 횟수 1~1000. 0으로 제한을 끄는 기능은 제공하지 않는다.
- 파일의 상대 경로(log file 포함)는 실행 작업 디렉터리 기준이다. 재시작 시 적용하며 hot reload는 이번 범위 밖이다.
- `[connection]`은 연결 정책, `[logging]`은 level/file/max_file_bytes/backups, `[runtime]`은 developer/banner/color를 받는다. 색상은 TTY와 NO_COLOR 조건도 충족해야 한다.

## 등록과 제안된 등록 이후 정책

- `connection.registration_timeout = 120`, CLI `--registration-timeout SECONDS`.
- 등록 제한은 accept 시 시작하며 입력으로 연장하지 않는다. 등록 완료 시 취소한다. 각 명령 처리 직전 및 등록 완료 승인 순간에도 기한을 검사해 이벤트 묶음 처리 중 넘긴 기한을 되살리지 않는다.
- 제안: `connection.ping_interval = 120`, `connection.pong_timeout = 60`; CLI `--ping-interval`, `--pong-timeout`.
- 등록 완료부터 시작하고 완성된 명령 수신을 활동으로 본다. 유휴 제한 시 서버 PING 토큰을 송신 큐에 넣는다. 해당 토큰의 PONG만 대기를 해제하며 다른 명령/다른 토큰은 PONG 만료 시각을 연장하지 않는다.
- 서버 PING은 `PING :token`; PONG의 일반/colon trailing 및 `PONG server :token` 형식을 처리한다. PING/PONG trailing 처리는 이번 기능에 필요한 범위에서 보완한다.
- 송신 큐에 넣은 시점부터 PONG 제한을 계산한다. 출력이 정체된 연결도 무한히 유지하지 않는다.
- 단조 시계 기반 상태는 소켓 종료 시 제거하여 FD 재사용에 영향을 주지 않는다. 테스트에서는 결정적 시간 입력으로 경계를 검증한다.

## PASS 실패 정책

제안 A: 연결당 3회 실패 시 종료 + IP당 60초 내 10회 실패 시 신규 접속을 300초 차단. 제안 B: 연결당 횟수 제한만. 제안 C: 첫 실패 즉시 종료 + IP 제한.

A는 오타 재시도를 허용하면서 재접속 우회를 제한한다. B는 공유 IP 영향이 적지만 재접속으로 우회 가능하다. C는 등록 실패 시 종료하는 일부 IRCd와 비슷하지만 현재 재시도 동작을 더 크게 바꾼다. 별도 선택 응답이 없는 동안 A를 구현 기본안으로 사용한다는 판단을 사용자에게 알렸다. 이는 사용자 확정값이 아닌 구현자의 제안이며 모든 수치는 설정으로 변경 가능하다.

채택 시 값은 설정/옵션으로 조절하고 누락 인자/이미 PASS 성공한 연결의 중복 명령은 실패 횟수에 포함하지 않는다. IP 차단은 기존 정상 연결을 끊지 않는다. 연결 종료는 오류 응답을 큐에 넣고 짧은 제한 안에 비차단으로 배출한 후 수행하여 마지막 464/ERROR가 사라지지 않게 한다. 추가 명령으로 마지막 시도 제한을 우회할 수 없다. 클라이언트가 송신 방향만 종료해도 읽을 수 있으므로, 읽기 EOF만으로 마지막 응답을 버리지 않는다.

## 근거

- InspIRCd: 기본 pingfreq 2m — https://docs.inspircd.org/4/configuration/#connect
- UnrealIRCd: pingfreq 권장 90~180초 — https://www.unrealircd.org/docs/Class_block
- UnrealIRCd: reject-on-auth-failure 및 IP 연결 제한 — https://www.unrealircd.org/docs/Allow_block / https://www.unrealircd.org/docs/Anti-flood_settings#connect-flood
- ElixIRCd: 등록 시 비밀번호 불일치 연결 종료 — https://www.elixircd.org/commands/connection/

120/60초 및 3회·10회/60초·300초는 RFC 강제가 아닌 이 프로젝트를 위한 제안이다.

## 검증

기본값/파일 부재/명시 파일 오류/타입/범위/CLI 우선순위/비밀정보 비노출, 단조 시계의 등록 및 PONG 만료, FD 재사용, 실제 TCP의 정상 PONG/오답/무응답, PASS 차단/복구를 테스트한다. 기존 회귀, GCC·Clang/UBSan, Docker 파일 mount를 확인한다. macOS/FreeBSD 네이티브 환경 부재는 명시한다.
