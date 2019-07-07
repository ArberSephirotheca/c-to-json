
BUILD_DIR = build

BUILD_SRC = $(BUILD_DIR)/CMakeCache.txt $(BUILD_DIR)/CMakeFiles

SRC = CMakeLists.txt src/CMakeLists.txt src/CToJSON.cpp src/JSONNodeDumper.cpp src/JSONNodeDumper.h

CMAKE = cmake

EXE = c-to-json

all: $(EXE)

init:
	@(test -d $(BUILD_DIR) || mkdir -p $(BUILD_DIR))

$(BUILD_SRC): init
	@(cd $(BUILD_DIR) && $(CMAKE) ..)

$(EXE): $(SRC) $(BUILD_SRC)
	(cd $(BUILD_DIR) && $(MAKE))
	cp $(BUILD_DIR)/bin/c-to-json $(EXE)
	strip $(EXE)

clean:
	rm -f c-to-json
	rm -rf build

.PHONY: init all
