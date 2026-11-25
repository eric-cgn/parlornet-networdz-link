# The toolchain ParlorNet Link is built with: Open Watcom C 2.0 (the 2026-11-01 build of the open-watcom-v2
# project), its 16-bit compiler, linker and resource compiler for Linux x86-64, with its Windows 3.x headers and
# libraries. Pinned by the snapshot's SHA-256 and the base image's digest, so every build uses the same tools.
# tools/build.sh builds this image and runs the build in it.
#
# Open Watcom is under the Sybase Open Watcom Public License 1.0 (license.txt, kept in /opt/watcom).
FROM alpine:3.20@sha256:d9e853e87e55526f6b2917df91a2115c36dd7c696a35be12163d44e6e2a4b6bc AS fetch
ADD --checksum=sha256:89e90b7544cf3ea4a38124ec4c104a5027f31101405d7115c3f833daa465bb48 \
    https://github.com/open-watcom/open-watcom-v2/releases/download/2026-11-01-Build/ow-snapshot.tar.xz /tmp/ow.tar.xz
RUN mkdir -p /opt/watcom \
    && tar -xJf /tmp/ow.tar.xz -C /opt/watcom ./binl64 ./h ./lib286 ./license.txt \
    && rm /tmp/ow.tar.xz

FROM alpine:3.20@sha256:d9e853e87e55526f6b2917df91a2115c36dd7c696a35be12163d44e6e2a4b6bc
COPY --from=fetch /opt/watcom /opt/watcom
ENV WATCOM=/opt/watcom PATH=/opt/watcom/binl64:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin \
    INCLUDE=/opt/watcom/h:/opt/watcom/h/win
