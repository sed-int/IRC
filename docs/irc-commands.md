# IRC 명령어 빠른 참조

이 저장소의 서버가 현재 지원하는 명령입니다. `make irc-help`로 같은 문서를 확인할 수 있습니다.

- 아래 형식은 서버에 전송하는 IRC 메시지입니다. 앞에 `/`를 붙이지 않으며, 각 줄은 CRLF(`\r\n`) 또는 LF(`\n`)로 끝냅니다. 서버 응답은 CRLF를 사용합니다.
- `<값>`은 바꿔 넣을 자리, `[항목]`은 생략 가능한 항목입니다. 꺾쇠와 대괄호는 실제로 입력하지 않습니다.
- `:텍스트`는 공백을 포함할 수 있는 마지막 인자입니다. 앞의 `:`를 붙여 보냅니다.
- 명령 이름은 대소문자를 구분하지 않습니다. 채널 작업과 메시지 전송 전에는 PASS·NICK·USER 등록을 완료해야 합니다.

## 접속·등록

```text
PASS <password>                         서버 비밀번호 전달
NICK <nickname>                         닉네임 설정·변경
USER <name> <host> <address> [:realname]  사용자 등록
CAP LS                                  클라이언트 기능 조회
QUIT [:reason]                          연결 종료
```

`nc localhost 6667`로 접속한 뒤 다음 명령을 한 줄씩 입력하고 Enter를 누릅니다. 비밀번호와 포트는 서버 실행 값에 맞춥니다.

등록 예시:

```text
PASS secret
NICK alice
USER alice 0 * :Alice
```

PASS 비밀번호는 `:secret`이 아닌 `secret`처럼 중간 인자로 전달합니다. USER 등록에는 앞의 세 인자를 사용하며, 마지막 실명은 현재 저장하지 않습니다. CAP은 현재 기능 협상을 지원하지 않고 `CAP * LS :None`을 고정 응답합니다.

## 채널

```text
JOIN <#channel>[,<#channel>...] [key1,key2,...]  채널 입장
PART <#channel>[,<#channel>...]                채널 퇴장
TOPIC <#channel> [:topic]                      주제 조회·설정
INVITE <nickname> <#channel>                   사용자 초대
KICK <#channel> <nick1>[,<nick2>...] [:reason]   사용자 강제 퇴장
```

```text
JOIN #general
JOIN #locked channelpass
JOIN #one,#two firstkey,secondkey
TOPIC #general :Welcome everyone!
TOPIC #general
INVITE bob #general
KICK #general bob :Please follow the rules
PART #general
```

- JOIN은 `#`으로 시작하는 채널을 지원하며, 키는 채널 목록과 같은 순서로 지정합니다. `JOIN 0`은 지원하지 않습니다.
- TOPIC은 주제 생략 시 조회하고 `TOPIC #general :`처럼 빈 텍스트를 보내면 빈 주제를 설정합니다. 채널에 참여해야 하며, `+t`가 설정되면 현재 구현에서는 조회·설정 모두 운영자 권한이 필요합니다.
- INVITE는 초대하는 사용자가 채널에 참여해야 하며, 초대 전용(`+i`) 채널에서는 운영자 권한도 필요합니다. KICK은 채널 운영자만 사용할 수 있습니다.
- PART의 퇴장 사유는 현재 처리하지 않습니다. 마지막 사용자가 나가면 채널은 삭제됩니다.

## 메시지·연결 확인

```text
PRIVMSG <target>[,<target>...] :text  채널 또는 사용자에게 메시지 전송
PING <token>                        연결 확인 요청 (PING :token도 지원)
PONG <token>                        서버 PING에 응답 (PONG :token도 지원)
```

```text
PRIVMSG #general :Hello everyone!
PRIVMSG bob :Hello Bob!
PRIVMSG bob,#general :Hello both!
PING :check-123
PONG :check-123
QUIT :Goodbye
```

개인 메시지 대상은 접속 중인 닉네임입니다. 서버가 보낸 PING에는 받은 토큰을 그대로 PONG으로 돌려줘야 하며, 토큰의 공백도 일치해야 합니다. 일반 IRC 클라이언트는 이를 자동 처리합니다.

## 채널 모드

```text
MODE <#channel>                     현재 모드 조회
MODE <#channel> <+modes|-modes> [arguments...]  채널 모드 변경
```

| 모드 | 의미 | 설정 | 해제 |
| --- | --- | --- | --- |
| i | 초대 전용 | `MODE #general +i` | `MODE #general -i` |
| t | 주제 접근을 운영자로 제한 | `MODE #general +t` | `MODE #general -t` |
| k | 입장 비밀번호 | `MODE #general +k secret` | `MODE #general -k` |
| o | 사용자에게 운영자 권한 부여 | `MODE #general +o bob` | `MODE #general -o bob` |
| l | 최대 참여 인원 | `MODE #general +l 10` | `MODE #general -l` |

변경에는 채널 운영자 권한이 필요합니다. `+l`의 값은 현재 참여 인원 이상인 양의 정수여야 합니다. `-k`에는 비밀번호 인자를 붙이지 않습니다.

같은 부호의 모드는 묶을 수 있으며, 필요한 인자는 모드 순서대로 전달합니다.

```text
MODE #general +ikl secret 10
MODE #general -ikl
```

`+i-k`처럼 한 메시지에 부호를 섞는 형식과 사용자 MODE는 지원하지 않습니다. 위 목록 외의 명령(예: NOTICE·LIST·WHO·HELP)도 현재 미지원이며, 알 수 없는 명령에는 별도 오류 응답을 보내지 않습니다.
