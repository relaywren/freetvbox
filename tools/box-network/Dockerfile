FROM freetvbox-box-shell AS box
FROM alpine:3
RUN apk add --no-cache iproute2 gcc musl-dev linux-headers
COPY --from=box /box/busybox /box/busybox
RUN for name in $(/box/busybox --list); do [ "$name" = busybox ] || [ "$name" = ip ] || ln -s busybox "/box/$name"; done
