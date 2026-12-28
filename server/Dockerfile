FROM python:3.13-alpine
RUN apk add --no-cache tzdata && adduser -D -u 10001 spil && mkdir /data && chown spil /data
COPY denmark_server.py /app/denmark_server.py
USER spil
VOLUME /data
EXPOSE 7787/udp
STOPSIGNAL SIGINT
CMD ["python", "-u", "/app/denmark_server.py", "--port", "7787", "--data", "/data"]
