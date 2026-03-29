FROM ubuntu:24.04

RUN apt-get update && \
    apt-get install -y --no-install-recommends \
        gcc \
        make \
        libc6-dev \
        tini && \
    rm -rf /var/lib/apt/lists/*

WORKDIR /app

COPY . .

RUN mkdir -p bin results/server && make all

EXPOSE 2121 38400-38409

ENTRYPOINT ["/usr/bin/tini", "--"]
CMD ["make", "runlb"]