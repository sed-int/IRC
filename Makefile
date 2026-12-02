#parameters====================================================================

CXX			= c++

COMMONFLAGS	=
CXXFLAGS	= $(COMMONFLAGS) -Wall -Wextra -Werror -std=c++98 -O2 $(LOG_ON_FLAG)
LDFLAGS		= $(COMMONFLAGS)

NAME	= ircserv
INCLUDE	= includes/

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
          $(POLLER_SRC) \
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
		  srcs/Command/PING/PING.cpp \
		  srcs/Command/PRIVMSG/PRIVMSG.cpp \
		  srcs/Command/QUIT/QUIT.cpp \
		  srcs/Command/TOPIC/TOPIC.cpp \
		  srcs/Command/USER/USER.cpp \
		  srcs/Command/CAP/CAP.cpp \
		  srcs/Server/FileContainer.cpp \
		  srcs/Server/FixedBufferArray.cpp \
		  srcs/Server/Message/Message.cpp \
		  srcs/Server/Server.cpp

OBJS	= $(SRCS:.cpp=.o)
DEPS = $(OBJS:.o=.d)

TARGET_OBJS = $(OBJS)

ifdef LOG_ON
	LOG_ON_FLAG = -DLOG_ON
else
endif

#rules=========================================================================

.PHONY: all
all :
	$(MAKE) $(NAME)

$(NAME) : $(TARGET_OBJS)
	$(CXX) -o $@ $(TARGET_OBJS) $(LDFLAGS)

.PHONY: logon
logon :
	$(MAKE) $(NAME) LOG_ON=0

#const options=================================================================

%.o : %.cpp
	$(CXX) $(CXXFLAGS) -MMD -MP -I$(INCLUDE) -c $< -o $@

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
