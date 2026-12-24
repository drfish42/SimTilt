FROM debian:trixie-slim
RUN apt-get update && apt-get install -y --no-install-recommends ca-certificates curl g++-mingw-w64-i686-posix && rm -rf /var/lib/apt/lists/*
# Dear ImGui 1.92.5, MIT license
RUN curl -fsSL --retry 3 https://codeload.github.com/ocornut/imgui/tar.gz/refs/tags/v1.92.5 -o /tmp/i.tgz \
 && echo '0eb50fe9aeba1a51f96b5843c7f630a32ed2e9362d693c61b87e4fa870cf826d  /tmp/i.tgz' | sha256sum -c - \
 && mkdir /opt/imgui && tar xzf /tmp/i.tgz -C /opt/imgui --strip-components 1 && rm /tmp/i.tgz
