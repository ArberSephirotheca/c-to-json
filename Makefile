
BUILD_DIR = build

BUILD_SRC = $(BUILD_DIR)/CMakeCache.txt $(BUILD_DIR)/CMakeFiles

SRC = CMakeLists.txt src/CMakeLists.txt src/CToJSON.cpp src/JSONNodeDumper.cpp src/JSONNodeDumper.h

CMAKE = cmake

EXE = c-to-json

DESTDIR = /usr/local
BINDIR = $(DESTDIR)/bin
SHAREDIR = $(DESTDIR)/share


all: $(EXE)

init:
	@(test -d $(BUILD_DIR) || mkdir -p $(BUILD_DIR))

$(BUILD_SRC): init
	@(cd $(BUILD_DIR) && $(CMAKE) ..)

$(EXE): $(SRC) $(BUILD_SRC)
	(cd $(BUILD_DIR) && $(MAKE))
	cp $(BUILD_DIR)/bin/c-to-json $(EXE)

install: $(EXE)
	mkdir -p $(BINDIR)
	cp -a $(BUILD_DIR)/bin/c-to-json $(BINDIR)/
	strip $(BINDIR)/c-to-json
	cp -a bin/cu-to-json $(BINDIR)/
	mkdir -p $(SHAREDIR)/c-to-json
	cp -a dist-include/ $(SHAREDIR)/c-to-json/include

uninstall:
	rm -f $(BINDIR)/c-to-json
	rm -f $(BINDIR)/cu-to-json
	rm -rf $(SHAREDIR)/c-to-json

clean:
	rm -f c-to-json
	rm -rf build

.PHONY: init all
