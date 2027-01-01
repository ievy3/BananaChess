# make ARCH=amd64 (this computer) or ARCH=arm64 (the handheld), after tools/setup-build.sh. Run it in WSL/Ubuntu 24.04.
include packaging/names.sh
ARCH ?= amd64
ENV_DIR ?= $(HOME)/.cache/banana-chess
OUT = $(ENV_DIR)/obj-$(ARCH)
VERSION := $(shell cat VERSION)
COMMIT := $(shell git describe --always --dirty --exclude='*' 2>/dev/null || echo local)
ifeq ($(ARCH),arm64)
TRIPLET = aarch64-linux-gnu
CXX = aarch64-linux-gnu-g++
TUNE = -mcpu=cortex-a55
else
TRIPLET = x86_64-linux-gnu
CXX = g++
# a stand-in server for tests, on this computer only: never in the handheld's build
TUNE = -DAPP_TEST_HOOKS
endif
ROOT = $(ENV_DIR)/$(ARCH)
CPPFLAGS = -Isrc -Ithird_party -I$(ROOT)/usr/include/SDL2 -I$(ROOT)/usr/include/$(TRIPLET) -I$(OUT)/inc
CXXFLAGS = -std=c++17 -O2 -g $(TUNE) $(SANITIZE) -Wall -Wextra -MMD -MP -pthread
LDFLAGS = -L$(OUT) -L$(ROOT)/usr/lib/$(TRIPLET) -Wl,--allow-shlib-undefined $(SANITIZE) -pthread -rdynamic
LIBS = -lSDL2_ttf -lSDL2 -lcurl

# what the tests link: no window
LOGIC = applog json lang store solves touch sha256 net/httpd net/phone_server lichess/api lichess/auth lichess/login lichess/games lichess/seek chess/fen chess/rules chess/puzzle update game/local game/session ui/board_input theme lichess/events lichess/stream net/http net/address
SRC = $(wildcard src/*.cpp src/*/*.cpp)
OBJS = $(SRC:src/%.cpp=$(OUT)/%.o) $(OUT)/qrcodegen.o $(OUT)/version.o

all: $(OUT)/$(APP_ID)
test: $(OUT)/test-unit $(OUT)/test-net
	$(OUT)/test-unit
	python3 -I tests/run_net.py $(OUT)/test-net

# curl's headers alone (its folder also holds the other architecture's C headers)
$(OUT)/inc/.stamp:
	mkdir -p $(OUT)/inc && ln -sfn $(ENV_DIR)/arm64/usr/include/aarch64-linux-gnu/curl $(OUT)/inc/curl && touch $@
# BananaOS's libcurl is used at run time. It's linked through an empty stand-in, so the binary asks for the functions by
# name only and not for the symbol versions of Ubuntu's build, which another build of libcurl doesn't have
$(OUT)/libcurl.so: Makefile
	mkdir -p $(OUT)
	for f in global_init easy_init easy_cleanup easy_reset easy_setopt easy_perform easy_strerror easy_getinfo slist_append slist_free_all; do \
		echo "void curl_$$f(void){}"; done | $(CXX:g++=gcc) -x c -shared -fPIC -Wl,-soname,libcurl.so.4 -o $@ -
$(OUT)/version.cpp: VERSION AUTHOR packaging/names.sh Makefile $(wildcard .git/HEAD .git/index)
	mkdir -p $(OUT)
	printf '#include "version.h"\nnamespace app { const char* const APP = "%s"; const char* const APP_ID = "%s"; const char* const REPOSITORY = "%s"; const char* const VERSION = "%s"; const char* const COMMIT = "%s"; const char* const AUTHOR = "%s"; }\n' '$(APP)' '$(APP_ID)' '$(REPOSITORY)' '$(VERSION)' '$(COMMIT)' "$$(cat AUTHOR)" > $@
$(OUT)/version.o: $(OUT)/version.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
$(OUT)/%.o: src/%.cpp $(OUT)/inc/.stamp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
$(OUT)/qrcodegen.o: third_party/qrcodegen/qrcodegen.cpp
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -c $< -o $@
$(OUT)/t_%.o: tests/%.cpp $(OUT)/inc/.stamp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
$(OUT)/$(APP_ID): $(OBJS) $(OUT)/libcurl.so
	$(CXX) $(OBJS) $(LDFLAGS) $(LIBS) -o $@
$(OUT)/test-unit $(OUT)/test-net: $(OUT)/test-%: $(OUT)/t_%.o $(LOGIC:%=$(OUT)/%.o) $(OUT)/version.o $(OUT)/libcurl.so
	$(CXX) $(filter %.o,$^) $(LDFLAGS) -lcurl -o $@
.PHONY: all test
.SECONDARY:
-include $(wildcard $(OUT)/*.d $(OUT)/*/*.d)
