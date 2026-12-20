FROM node:24-bookworm-slim@sha256:115c0283a4266dd3efe6c0cd3841738842d8fd66fb8b4fd2eebbaee2ff7d27b8 AS base

RUN apt-get update \
    && apt-get install -y --no-install-recommends ca-certificates cmake g++ ninja-build \
    && rm -rf /var/lib/apt/lists/* \
    && npm install --global --no-audit --no-fund pnpm@11.25.0 \
    && install -d -o node -g node /work /work/build

ENV CMAKE_GENERATOR=Ninja OPENSPEC_TELEMETRY=0
USER node
WORKDIR /work
COPY --chown=node:node package.json pnpm-lock.yaml ./
RUN pnpm install --frozen-lockfile --ignore-scripts

CMD ["pnpm", "run", "check"]

FROM base AS vulkan
USER root
RUN apt-get update \
    && apt-get install -y --no-install-recommends glslang-tools libvulkan-dev \
        mesa-vulkan-drivers vulkan-validationlayers \
    && rm -rf /var/lib/apt/lists/*
USER node

FROM base AS dev
