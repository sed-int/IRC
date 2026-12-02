#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
build_dir=$(mktemp -d "${TMPDIR:-/tmp}/irc-tests.XXXXXX")
trap 'rm -rf "$build_dir"' EXIT HUP INT TERM
compiler=${CXX:-c++}
flags=${CXXFLAGS:--std=c++17 -pedantic-errors -Wall -Wextra -Werror -O1}
if [ "${1:-}" = "--poller" ]; then
    poller_source=$("${MAKE:-make}" -s print-poller-source)
    $compiler $flags -Iincludes tests/poller_test.cpp "$poller_source" \
        srcs/Server/MonotonicClock.cpp -o "$build_dir/poller"
    "$build_dir/poller"
    exit 0
fi
repositories="srcs/Repository/InMemoryUserRepository.cpp srcs/Repository/InMemoryChannelRepository.cpp"
# Intentional splitting: compiler flags and source lists are shell words.
$compiler $flags -Iincludes tests/core_test.cpp $repositories \
    srcs/Service/MessageSender.cpp srcs/Service/ChatService.cpp -o "$build_dir/core"
"$build_dir/core"
$compiler $flags -Iincludes tests/dispatcher_test.cpp srcs/Command/CommandDispatcher.cpp \
    srcs/Server/Message/Message.cpp -o "$build_dir/dispatcher"
"$build_dir/dispatcher"
$compiler $flags -Iincludes tests/sender_test.cpp $repositories srcs/Service/MessageSender.cpp \
    srcs/Server/SocketMessageSender.cpp srcs/Server/OutgoingMessageQueue.cpp -o "$build_dir/sender"
"$build_dir/sender"
$compiler $flags -Iincludes tests/deadlines_test.cpp srcs/Server/ConnectionDeadlines.cpp \
    -o "$build_dir/deadlines"
"$build_dir/deadlines"
if [ "${1:-}" != "--unit" ]; then
    sources=$("${MAKE:-make}" -s print-sources)
    server_sources=""
    for source in $sources; do
        if [ "$source" != srcs/main.cpp ]; then server_sources="$server_sources $source"; fi
    done
    $compiler $flags -Iincludes tests/server_event_test.cpp $server_sources -o "$build_dir/server-event"
    "$build_dir/server-event"
    $compiler $flags -Iincludes $sources -o "$build_dir/ircserv"
    python3 tests/integration.py "$build_dir/ircserv"
fi
