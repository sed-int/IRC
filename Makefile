#parameters====================================================================

CXX			= c++

COMMONFLAGS	=
CXXFLAGS	= $(COMMONFLAGS) -Wall -Wextra -Werror -std=c++17 -O2
LDFLAGS		= $(COMMONFLAGS) -pthread

NAME	= ircserv
INCLUDE	= includes/
CPPFLAGS = -I$(INCLUDE) -I.build -isystem third_party/spdlog/include -isystem third_party/tomlplusplus
PYTHON ?= python3
VERSION ?= $(shell cat VERSION)
REVISION ?=
.DEFAULT_GOAL := all

#docker========================================================================

DOCKER ?= docker
DOCKER_IMAGE ?= ft-irc:local
DOCKER_CONTAINER ?= ft-irc
DOCKER_LOG_VOLUME ?= ft-irc-logs
DOCKER_BIND ?= 127.0.0.1
HOST_PORT ?= 6667
IRC_PORT ?= 6667
export IRC_PASSWORD
export IRC_ARGS

#sources=======================================================================

HOST_OS := $(shell uname -s)
ifeq ($(HOST_OS),Linux)
POLLER_SRC = srcs/Server/Poller/EpollPoller.cpp
else ifneq ($(filter $(HOST_OS),Darwin FreeBSD),)
POLLER_SRC = srcs/Server/Poller/KqueuePoller.cpp
else
$(error Unsupported operating system: $(HOST_OS))
endif

SRCS	= srcs/main.cpp \
          srcs/Config.cpp \
          srcs/RuntimeOptions.cpp \
          srcs/Logger.cpp \
          srcs/BuildInfo.cpp \
          srcs/StartupBanner.cpp \
          $(POLLER_SRC) \
          srcs/Server/ConnectionPolicy.cpp \
          srcs/Server/ConnectionDeadlines.cpp \
          srcs/Server/MonotonicClock.cpp \
		  srcs/Repository/InMemoryUserRepository.cpp \
		  srcs/Repository/InMemoryChannelRepository.cpp \
		  srcs/Service/ChatService.cpp \
		  srcs/Service/Cap.cpp \
		  srcs/Service/Invite.cpp \
		  srcs/Service/Join.cpp \
		  srcs/Service/Kick.cpp \
		  srcs/Service/Mode.cpp \
		  srcs/Service/Nick.cpp \
		  srcs/Service/Part.cpp \
		  srcs/Service/Pass.cpp \
		  srcs/Service/Ping.cpp \
		  srcs/Service/Privmsg.cpp \
		  srcs/Service/Topic.cpp \
		  srcs/Service/User.cpp \
		  srcs/Service/MessageSender.cpp \
		  srcs/Server/OutgoingMessageQueue.cpp \
		  srcs/Server/SocketMessageSender.cpp \
		  srcs/Command/CommandDispatcher.cpp \
		  srcs/Command/INVITE/INVITE.cpp \
		  srcs/Command/JOIN/JOIN.cpp \
		  srcs/Command/KICK/KICK.cpp \
		  srcs/Command/MODE/MODE.cpp \
		  srcs/Command/NICK/NICK.cpp \
		  srcs/Command/PART/PART.cpp \
		  srcs/Command/PASS/PASS.cpp \
		  srcs/Command/PONG/PONG.cpp \
		  srcs/Command/PING/PING.cpp \
		  srcs/Command/PRIVMSG/PRIVMSG.cpp \
		  srcs/Command/QUIT/QUIT.cpp \
		  srcs/Command/TOPIC/TOPIC.cpp \
		  srcs/Command/USER/USER.cpp \
		  srcs/Command/CAP/CAP.cpp \
		  srcs/Server/FileContainer.cpp \
		  srcs/Server/FixedBufferArray.cpp \
		  srcs/Protocol/IrcMessageParser.cpp \
          srcs/Protocol/CommandParser.cpp \
          srcs/Protocol/ModeParser.cpp \
		  srcs/Server/Server.cpp

OBJS	= $(SRCS:.cpp=.o)
DEPS = $(OBJS:.o=.d)

TARGET_OBJS = $(OBJS)

#rules=========================================================================

.PHONY: all
all :
	$(MAKE) $(NAME)

.PHONY: linux bsd
linux:
	@test "$(HOST_OS)" = Linux || { echo "linux requires a Linux host; use docker-build for a Linux container." >&2; exit 1; }
	$(MAKE) all

bsd:
	@case "$(HOST_OS)" in FreeBSD|Darwin) ;; *) echo "bsd requires FreeBSD or macOS (kqueue)." >&2; exit 1 ;; esac
	$(MAKE) all

$(NAME) : $(TARGET_OBJS)
	$(CXX) -o $@ $(TARGET_OBJS) $(LDFLAGS)

.PHONY: logon
logon :
	$(MAKE) $(NAME)
	@echo 'Use ./ircserv <port> <password> --dev for debug logging.'

#const options=================================================================

%.o : %.cpp
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) -pthread -MMD -MP -c $< -o $@

.PHONY: FORCE prepare-build-info
FORCE:

prepare-build-info: .build/BuildInfo.generated.hpp

.build/BuildInfo.generated.hpp: FORCE
	@$(PYTHON) scripts/generate_build_info.py --version "$(VERSION)" --revision "$(REVISION)"

srcs/BuildInfo.o: .build/BuildInfo.generated.hpp

.PHONY: clean
clean :
	rm -f $(OBJS) $(DEPS)

.PHONY: fclean
fclean :
	$(MAKE) clean
	rm -f $(NAME)

.PHONY: re
re :
	$(MAKE) fclean
	$(MAKE) all

.PHONY: lre
lre :
	$(MAKE) fclean
	$(MAKE) logon

-include $(DEPS)

.PHONY: test test-unit test-poller print-sources print-poller-source
test:
	MAKE="$(MAKE)" sh tests/run.sh

test-unit:
	MAKE="$(MAKE)" sh tests/run.sh --unit

print-sources:
	@echo $(SRCS)

test-poller:
	MAKE="$(MAKE)" sh tests/run.sh --poller

print-poller-source:
	@echo $(POLLER_SRC)

.PHONY: docker-build docker-run docker-stop docker-logs help irc-help
docker-build:
	$(DOCKER) build --build-arg IRC_REVISION="$(if $(REVISION),$(REVISION),$(shell $(PYTHON) scripts/generate_build_info.py --print-revision))" \
		--build-arg IRC_VERSION="$(VERSION)" --build-arg SOURCE_DATE_EPOCH -t "$(DOCKER_IMAGE)" .

docker-run:
	@test -n "$$IRC_PASSWORD" || { echo "Set IRC_PASSWORD before running the container." >&2; exit 1; }
	@$(DOCKER) run --rm -d --name "$(DOCKER_CONTAINER)" \
		-p "$(DOCKER_BIND):$(HOST_PORT):$(IRC_PORT)" \
		-v "$(DOCKER_LOG_VOLUME):/var/log/irc" \
		"$(DOCKER_IMAGE)" "$(IRC_PORT)" "$$IRC_PASSWORD" $$IRC_ARGS

docker-stop:
	$(DOCKER) stop "$(DOCKER_CONTAINER)"

docker-logs:
	$(DOCKER) logs "$(DOCKER_CONTAINER)"

irc-help:
	@cat docs/irc-commands.md

help:
	@printf '%s\n' \
		'make [all]       Build for the current OS (epoll or kqueue)' \
		'make linux       Build on Linux (epoll)' \
		'gmake bsd        Build on FreeBSD (kqueue); use make bsd on macOS' \
		'make re          Clean and rebuild' \
		'make test        Run unit and TCP integration tests' \
		'make test-poller Run socket event contract tests' \
		'make irc-help    Show supported IRC commands and examples' \
		'make docker-build Build the Linux image' \
		'IRC_PASSWORD=secret make docker-run  Start an existing image in the background' \
		'make docker-logs Show container logs' \
		'make docker-stop Stop and automatically remove the container' \
		'Runtime: ./ircserv --help | --version | <port> <password> --dev' \
		'Docker overrides: DOCKER DOCKER_IMAGE DOCKER_CONTAINER DOCKER_LOG_VOLUME DOCKER_BIND HOST_PORT IRC_PORT IRC_ARGS'
