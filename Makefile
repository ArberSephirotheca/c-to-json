
BUILD_DIR = build

BUILD_SRC = $(BUILD_DIR)/CMakeCache.txt $(BUILD_DIR)/CMakeFiles

SRC = CMakeLists.txt src/CMakeLists.txt src/CToJSON.cpp src/JSONNodeDumper.cpp src/JSONNodeDumper.h src/LaunchParams.cpp

CMAKE = cmake

# WINDOWS_BUILD is set by the cross-compile docker image (docker/win.Dockerfile)
# to flag that we're producing PE binaries. It drives the .exe suffix and the
# .zip-vs-.tar.bz2 packaging choice.
ifdef WINDOWS_BUILD
EXEEXT := .exe
BDIST_NAME := c-to-json-bin.zip
else
EXEEXT :=
BDIST_NAME := c-to-json-bin.tar.bz2
endif

EXE = $(BUILD_DIR)/bin/c-to-json$(EXEEXT)
BDIST_ARCHIVE = $(BUILD_DIR)/$(BDIST_NAME)

DESTDIR = /usr/local
BINDIR = $(DESTDIR)/bin
SHAREDIR = $(DESTDIR)/share
GITLAB_CACHE = /tmp/gitlab-cache

all: $(EXE)

init:
	@(test -d $(BUILD_DIR) || mkdir -p $(BUILD_DIR))
	@(test -f $(BUILD_DIR)/CMakeCache.txt || cmake -DCMAKE_BUILD_TYPE=Release -S . -B $(BUILD_DIR))

$(EXE): init $(SRC)
	+cmake --build $(BUILD_DIR)

# Run the Python test harness against the locally-built binary. Deps are
# managed via uv from the root pyproject.toml; first run materialises a
# .venv automatically.
test: $(EXE)
	uv run pytest

gitlab-build:
	 gitlab-runner exec docker build --cache-dir=${GITLAB_CACHE} --docker-cache-dir=${GITLAB_CACHE} --docker-volumes=${GITLAB_CACHE}

gitlab-compile-16:
	 gitlab-runner exec docker compile --env VERSION=16 --cache-dir=${GITLAB_CACHE} --docker-cache-dir=${GITLAB_CACHE} --docker-volumes=${GITLAB_CACHE}

gitlab-compile-17:
	 gitlab-runner exec docker compile --env VERSION=17 --cache-dir=${GITLAB_CACHE} --docker-cache-dir=${GITLAB_CACHE} --docker-volumes=${GITLAB_CACHE}

gitlab-compile-19:
	 gitlab-runner exec docker compile --env VERSION=19 --cache-dir=${GITLAB_CACHE} --docker-cache-dir=${GITLAB_CACHE} --docker-volumes=${GITLAB_CACHE}

gitlab-compile-20:
	 gitlab-runner exec docker compile --env VERSION=20 --cache-dir=${GITLAB_CACHE} --docker-cache-dir=${GITLAB_CACHE} --docker-volumes=${GITLAB_CACHE}

gitlab-compile-21:
	 gitlab-runner exec docker compile --env VERSION=21 --cache-dir=${GITLAB_CACHE} --docker-cache-dir=${GITLAB_CACHE} --docker-volumes=${GITLAB_CACHE}

gitlab-compile-22:
	 gitlab-runner exec docker compile --env VERSION=22 --cache-dir=${GITLAB_CACHE} --docker-cache-dir=${GITLAB_CACHE} --docker-volumes=${GITLAB_CACHE}

gitlab-compile-23:
	 gitlab-runner exec docker compile --env VERSION=23 --cache-dir=${GITLAB_CACHE} --docker-cache-dir=${GITLAB_CACHE} --docker-volumes=${GITLAB_CACHE}

gitlab: gitlab-build gitlab-compile-16 gitlab-compile-17 gitlab-compile-19 gitlab-compile-20 gitlab-compile-21 gitlab-compile-22 gitlab-compile-23


install: $(EXE)
	mkdir -p $(BINDIR)
	cp -a $(BUILD_DIR)/bin/c-to-json$(EXEEXT) $(BINDIR)/
	cp -a $(BUILD_DIR)/bin/c-launch-params$(EXEEXT) $(BINDIR)/
ifeq ($(EXEEXT),)
	strip $(BINDIR)/c-to-json
	strip $(BINDIR)/c-launch-params
endif
	cp -a src/cu-to-json $(BINDIR)/
	cp -a src/cu-launch-params $(BINDIR)/
	mkdir -p $(SHAREDIR)/c-to-json
	cp -a dist-include/ $(SHAREDIR)/c-to-json/include

uninstall:
	rm -f $(BINDIR)/c-to-json$(EXEEXT)
	rm -f $(BINDIR)/cu-to-json
	rm -f $(BINDIR)/c-launch-params$(EXEEXT)
	rm -f $(BINDIR)/cu-launch-params
	rm -rf $(SHAREDIR)/c-to-json

bdist:
	$(eval TMP := $(shell mktemp -d))
	$(MAKE) install DESTDIR=$(TMP)
	rm -f $(BDIST_ARCHIVE)
ifdef WINDOWS_BUILD
	cd $(TMP) && zip -r $(abspath $(BDIST_ARCHIVE)) .
else
	tar jcvf $(BDIST_ARCHIVE) -C $(TMP) .
endif
	rm -rf $(TMP)

clean:
	rm -f c-to-json
	rm -rf build

.PHONY: init all bindist install uninstall clean
