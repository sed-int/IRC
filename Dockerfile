FROM debian:trixie-slim AS build

RUN apt-get update \
    && apt-get install -y --no-install-recommends g++ make python3 \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /build
COPY Makefile VERSION ./
COPY scripts/ scripts/
COPY third_party/ third_party/
COPY includes/ includes/
COPY srcs/ srcs/
ARG IRC_VERSION
ARG IRC_REVISION=unknown
ARG SOURCE_DATE_EPOCH
RUN make -j2 linux VERSION="${IRC_VERSION:-$(cat VERSION)}" REVISION="$IRC_REVISION"

FROM debian:trixie-slim

RUN apt-get update \
    && apt-get install -y --no-install-recommends libstdc++6 \
    && rm -rf /var/lib/apt/lists/* \
    && mkdir -p /var/log/irc \
    && chown 10001:10001 /var/log/irc

COPY --from=build /build/ircserv /usr/local/bin/ircserv
COPY third_party/spdlog/LICENSE /usr/share/licenses/ircserv/LICENSE.spdlog
COPY third_party/tomlplusplus/LICENSE /usr/share/licenses/ircserv/LICENSE.tomlplusplus
COPY ircserv.example.toml /etc/irc/ircserv.example.toml
COPY third_party/spdlog/include/spdlog/fmt/bundled/format.h /usr/share/licenses/ircserv/fmt-format.h
ENV IRC_LOG_FILE=/var/log/irc/ircserv.log
USER 10001:10001
EXPOSE 6667
STOPSIGNAL SIGTERM
ENTRYPOINT ["/usr/local/bin/ircserv"]
