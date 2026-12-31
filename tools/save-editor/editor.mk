ARDENS_SRC ?= $(HOME)/code/arduboy/Ardens
SDL3_PREFIX ?= /opt/homebrew
EDITOR_DIR := tools/save-editor
EDITOR_APP := $(BUILD_DIR)/SaveEditor.app
EDITOR_BIN := $(EDITOR_APP)/Contents/MacOS/SaveEditor
IMGUI_DIR := $(ARDENS_SRC)/deps/imgui
EDITOR_FLAGS = -std=c++17 -DTEST -I. -Itst/host -I$(ARDENS_SRC)/src -I$(ARDENS_SRC)/deps/bitsery/include -I$(ARDENS_SRC)/deps/rapidjson/include -I$(IMGUI_DIR) -I$(SDL3_PREFIX)/include
EDITOR_SRC := $(HOST_SAVE_SOURCES) $(EDITOR_DIR)/main.cpp $(EDITOR_DIR)/Ardens.cpp
EDITOR_GUI := $(addprefix $(IMGUI_DIR)/imgui, .cpp _widgets.cpp _draw.cpp _tables.cpp _impl_sdl3.cpp _impl_sdlrenderer3.cpp)
EDITOR_OBJ := $(addprefix $(BUILD_DIR)/editor/,$(notdir $(EDITOR_GUI:.cpp=.o))) $(addprefix $(BUILD_DIR)/editor/,$(EDITOR_SRC:.cpp=.o))
$(BUILD_DIR)/editor/%.o: $(IMGUI_DIR)/%.cpp
	@mkdir -p $(@D)
	$(CXX) $(EDITOR_FLAGS) -MMD -c $< -o $@
$(BUILD_DIR)/editor/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(EDITOR_FLAGS) -MMD -c $< -o $@
-include $(EDITOR_OBJ:.o=.d)
$(EDITOR_BIN): $(EDITOR_OBJ) $(EDITOR_DIR)/Info.plist
	@mkdir -p $(@D)
	$(CXX) $(EDITOR_OBJ) -L$(SDL3_PREFIX)/lib -lSDL3 -o $@
	cp $(EDITOR_DIR)/Info.plist $(EDITOR_APP)/Contents/
.PHONY: save-editor run-save-editor test-save-editor
save-editor: $(EDITOR_BIN)
run-save-editor: save-editor
	$(EDITOR_BIN)
test-save-editor: save-editor playtest-saves
	$(EDITOR_BIN) --test
	SDL_VIDEO_DRIVER=dummy SDL_RENDER_DRIVER=software $(EDITOR_BIN) --smoke
