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
python3 tests/build_info_test.py
"${MAKE:-make}" -s prepare-build-info
includes="-Iincludes -I.build -isystem third_party/spdlog/include -isystem third_party/tomlplusplus -pthread"
$compiler $flags $includes -c srcs/Logger.cpp -o "$build_dir/logger.o"
logger="$build_dir/logger.o"
$compiler $flags $includes -c srcs/Config.cpp -o "$build_dir/config.o"
config="$build_dir/config.o"
# Intentional splitting: compiler flags and source lists are shell words.
$compiler $flags $includes tests/core_test.cpp $repositories \
    srcs/Service/MessageSender.cpp srcs/Service/ChatService.cpp "$logger" -o "$build_dir/core"
"$build_dir/core"
$compiler $flags -Iincludes tests/dispatcher_test.cpp srcs/Command/CommandDispatcher.cpp \
    srcs/Protocol/IrcMessageParser.cpp -o "$build_dir/dispatcher"
"$build_dir/dispatcher"
$compiler $flags -Iincludes tests/parser_test.cpp srcs/Protocol/IrcMessageParser.cpp -o "$build_dir/parser"
"$build_dir/parser"
$compiler $flags -Iincludes tests/command_parser_test.cpp srcs/Protocol/IrcMessageParser.cpp \
    srcs/Protocol/CommandParser.cpp srcs/Protocol/ModeParser.cpp -o "$build_dir/command-parser"
"$build_dir/command-parser"
$compiler $flags $includes tests/sender_test.cpp $repositories srcs/Service/MessageSender.cpp \
    srcs/Server/SocketMessageSender.cpp srcs/Server/OutgoingMessageQueue.cpp "$logger" -o "$build_dir/sender"
"$build_dir/sender"
$compiler $flags -Iincludes tests/deadlines_test.cpp srcs/Server/ConnectionDeadlines.cpp \
    -o "$build_dir/deadlines"
$compiler $flags -Iincludes tests/connection_policy_test.cpp srcs/Server/ConnectionPolicy.cpp -o "$build_dir/policy"
"$build_dir/policy"
"$build_dir/deadlines"
$compiler $flags $includes tests/runtime_test.cpp srcs/RuntimeOptions.cpp \
    srcs/BuildInfo.cpp srcs/StartupBanner.cpp "$logger" "$config" -o "$build_dir/runtime"
"$build_dir/runtime" "$build_dir" > "$build_dir/runtime.log"
tail -n 1 "$build_dir/runtime.log"
$compiler $flags $includes tests/config_test.cpp srcs/RuntimeOptions.cpp "$config" "$logger" -o "$build_dir/config-test"
mkdir "$build_dir/config-files"
"$build_dir/config-test" "$build_dir/config-files"
if [ "${1:-}" != "--unit" ]; then
    sources=$("${MAKE:-make}" -s print-sources)
    server_sources=""
    for source in $sources; do
        if [ "$source" != srcs/main.cpp ] && [ "$source" != srcs/Logger.cpp ] && [ "$source" != srcs/Config.cpp ]; then server_sources="$server_sources $source"; fi
    done
    $compiler $flags $includes tests/server_event_test.cpp $server_sources "$logger" "$config" -o "$build_dir/server-event"
    "$build_dir/server-event"
    $compiler $flags $includes srcs/main.cpp $server_sources "$logger" "$config" -o "$build_dir/ircserv"
    python3 tests/integration.py "$build_dir/ircserv"
    python3 tests/observability.py "$build_dir/ircserv"
    python3 tests/connection_integration.py "$build_dir/ircserv"
    python3 tests/parser_integration.py "$build_dir/ircserv"
fi
