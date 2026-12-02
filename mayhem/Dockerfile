# syntax=docker/dockerfile:1.7
# Commit image for tuna (OBS Studio "now playing" plugin, C++17/Qt6). Small form on the org base.
FROM ghcr.io/savantenvs/base:20261023

ARG COMMIT
ARG REPO_URL
ARG SOURCE_DATE_EPOCH
ARG SANITIZER_FLAGS
ARG COVERAGE_FLAGS=
ARG MAYHEM_JOBS=

# Upstream's build deps (top-level CMakeLists.txt): libobs + obs-frontend-api, Qt6 Widgets/Core, curl,
# zlib, libmpdclient; cmake/pkg-config to drive it.
USER root
RUN [ -n "$SOURCE_DATE_EPOCH" ] && repro-sources-list.sh || true ; \
    apt-get update && apt-get install -yq --no-install-recommends \
        cmake pkg-config git ca-certificates libobs-dev qt6-base-dev libcurl4-openssl-dev zlib1g-dev \
        libmpdclient-dev libx11-dev \
 && rm -rf /var/lib/apt/lists/*

# deps/CMakeLists.txt FetchContent-clones taglib v2.3.1 at configure time; pre-fetch that exact
# commit so build.sh configures offline (FETCHCONTENT_SOURCE_DIR_TAGLIB).
ARG TAGLIB_VER=2.3.1
# sha of the annotated tag object refs/tags/v2.3.1
ARG TAGLIB_TAG_SHA=143182b7e35b1f766b5aa368cac36e5ea6456c19
RUN d=/opt/toolchains/deps/taglib-${TAGLIB_VER} && mkdir -p "$d" \
 && git clone -q --depth 1 --branch v${TAGLIB_VER} --recurse-submodules --shallow-submodules \
        https://github.com/taglib/taglib.git "$d/src" \
 && test "$(git -C "$d/src" rev-parse v${TAGLIB_VER})" = "$TAGLIB_TAG_SHA" \
 && rm -rf "$d/src/.git" && chmod -R a+rX "$d"
USER mayhem

WORKDIR /mayhem
COPY --chown=2000:2000 . /mayhem

RUN if [ -x /opt/mayhem/ccache/prefill ]; then /opt/mayhem/ccache/prefill bash mayhem/build.sh; \
    else bash mayhem/build.sh; fi

RUN if [ -f mayhem/test.sh ]; then bash mayhem/test.sh; else echo "no mayhem/test.sh"; fi

LABEL org.opencontainers.image.source="${REPO_URL}" \
      org.opencontainers.image.revision="${COMMIT}" \
      rlenv.tier="commit" \
      rlenv.source_date_epoch="${SOURCE_DATE_EPOCH}" \
      rlenv.user="mayhem"

USER mayhem
WORKDIR /mayhem
