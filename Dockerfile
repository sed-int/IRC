FROM debian:trixie-slim AS build

RUN apt-get update \
    && apt-get install -y --no-install-recommends g++ make \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /build
COPY Makefile ./
COPY includes/ includes/
COPY srcs/ srcs/
RUN make -j2 linux

FROM debian:trixie-slim

RUN apt-get update \
    && apt-get install -y --no-install-recommends libstdc++6 \
    && rm -rf /var/lib/apt/lists/*

COPY --from=build /build/ircserv /usr/local/bin/ircserv
USER 10001:10001
EXPOSE 6667
STOPSIGNAL SIGTERM
ENTRYPOINT ["/usr/local/bin/ircserv"]
