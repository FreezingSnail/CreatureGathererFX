.PHONY: help setup doctor test test-debug testvm testvm-debug sim-test gen gen-if-needed gen-data gen-sprites gen-fixtures music-convert pack full build mini ram ram-report run dev arena-demo arena-test arena-package lure-demo dungeon-build dungeon-demo dungeon-smoke lure-world-preview check final-gate verify-generated test-manifest music-catalog-check test-generated-libs test-doctor test-fxtest-ram test-avr-build-budget test-world-script-profile world-script-profile-check test-encounter-profile encounter-profile-check encounter-packed-profile-check fxtest fxtest-headless fxtest-demo audio-smoke fxtest-spike fxtest-preflight fxtest-headless-preflight fxtest-selection fxtest-build fxtest-compile-all fxtest-run new-fxtest suite-report clean-build-artifacts test-clean-build-artifacts spec test-spec test-contracts test-open-bay test-beta-area playtest-saves test-playtest-saves test-playtest-picker

# Public command API. Override tool, board, and output variables per workspace/CI.
CXX ?= g++
ARDUINO_CLI ?= arduino-cli
FQBN ?= arduboy-homemade:avr:arduboy-fx
MINI_FQBN ?= arduboy-homemade:avr:arduboy-mini
# Shared AVR toolchain properties for shipping and device-test builds. Relaxed
# linking plus shared function prologues save flash without changing measured
# static RAM or painted stack. Shipping builds add the no-USB entry separately.
AVR_RELAX_FLAGS ?= -mrelax -mcall-prologues -fno-move-loop-invariants -mstrict-X
# -fno-gcse at link for shipping FX and matched device links (confirmed on
# compiler.c.elf.extra_flags), and compile-wide for shipping C++ only via
# AVR_SHIPPING_CPP_FLAGS (biug.12). AVR_RELAX_FLAGS and the C compile
# flags stay unchanged. Mini inherits the shipping C++ compile flags (so it
# also gets compile-wide -fno-gcse) but uses AVR_MINI_BUILD_PROPERTIES to keep
# its baseline link flags (no FX-only link -fno-gcse).
AVR_LINK_GCSE_FLAGS ?= -fno-gcse
# Propagate only battle-profile selection to tests, preserving their USB entry.
# There is no world-VM profile selector anymore (packet .8): the single
# event VM is always compiled, and the world-script guard always runs.
BATTLE_AUTO_REPLACE_FLAGS = $(filter -DCGFX_BATTLE_AUTO_REPLACE -DCGFX_BATTLE_AUTO_REPLACE=%,$(AVR_SHIPPING_CPP_FLAGS))
# Instrument FX test firmware with the logical read counter while preserving
# the stock USB main used by the serial P/F harness. AUDIO=1 adds the same
# engine defines as shipping plus the compact diagnostics so audio proofs and
# stack measurements can read underruns/error/service gap. AUDIO=0 is
# byte-identical to the previous profiles.
AVR_FXTEST_CPP_FLAGS ?= $(AVR_RELAX_FLAGS) -DFX_READ_COUNTER -DCGFX_DUEL_BATTLE $(BATTLE_AUTO_REPLACE_FLAGS)
# FX ships with music. Instrumented suites opt in separately to fit USB diagnostics.
FXTEST_AUDIO := $(or $(AUDIO),0)
AUDIO ?= 1
AVR_AUDIO_DEFINES = -DCGFX_AUDIO=1 -DATM_HAS_FX_COMPACT=1 -DATM_FX_COMPACT_LOOP=1 -DATM_FX_COMPACT_LOOP_STREAMING=1 -DATM_FX_COMPACT_RING=64
# AVR GCC 7.3, measured on the complete FX image (9d7x). Keep the audio smoke
# sketch on the same size profile as shipping C and C++ code.
AVR_AUDIO_SIZE_FLAGS = -fno-tree-dominator-opts -fno-tree-fre -fno-tree-scev-cprop -fno-partial-inlining -fno-tree-loop-im
AVR_AUDIO_FLAGS = $(if $(filter 1,$(AUDIO)),$(AVR_AUDIO_DEFINES) $(AVR_AUDIO_SIZE_FLAGS))
AVR_FXTEST_AUDIO_FLAGS = $(if $(filter 1,$(FXTEST_AUDIO)),$(AVR_AUDIO_DEFINES) $(AVR_AUDIO_SIZE_FLAGS) -DATM_FX_COMPACT_DIAG=1)
AVR_FXTEST_BUILD_PROPERTIES ?= --build-property "compiler.cpp.extra_flags=$(AVR_FXTEST_CPP_FLAGS) $(AVR_FXTEST_AUDIO_FLAGS)" \
	--build-property "compiler.c.extra_flags=$(AVR_RELAX_FLAGS) $(AVR_FXTEST_AUDIO_FLAGS)" \
	--build-property "compiler.c.elf.extra_flags=$(AVR_RELAX_FLAGS) $(AVR_LINK_GCSE_FLAGS)"
# The dedicated duel suite must compile every TU with the compact duel profile;
# a sketch-local define alone would not reach separately compiled TUs and could
# silently build a legacy implementation. Selected for test_battle_duel only.
AVR_FXTEST_DUEL_BUILD_PROPERTIES ?= --build-property "compiler.cpp.extra_flags=$(AVR_FXTEST_CPP_FLAGS) -DCGFX_BATTLE_NO_FACTS -DCGFX_BATTLE_COMPACT_RESULT -DCGFX_DUEL_BATTLE $(AVR_FXTEST_AUDIO_FLAGS)" \
	--build-property "compiler.c.extra_flags=$(AVR_RELAX_FLAGS) $(AVR_FXTEST_AUDIO_FLAGS)" \
	--build-property "compiler.c.elf.extra_flags=$(AVR_RELAX_FLAGS) $(AVR_LINK_GCSE_FLAGS)"
# Production-data device suites run without TEST/FX_READ_COUNTER so
# LureStation reads the actual packed cart rows instead of fixture
# substitutions. Keep the duel compact profile and shipping arena symbols so
# World.cpp links the same consumers as shipping.
AVR_FXTEST_PROD_CPP_FLAGS ?= $(AVR_RELAX_FLAGS) $(BATTLE_AUTO_REPLACE_FLAGS) -DCGFX_BATTLE_NO_FACTS -DCGFX_BATTLE_COMPACT_RESULT -DCGFX_DUEL_BATTLE -DCGFX_ARENA_SHIPPING -DCGFX_VM_CART_PROFILE
AVR_FXTEST_PROD_BUILD_PROPERTIES ?= --build-property "compiler.cpp.extra_flags=$(AVR_FXTEST_PROD_CPP_FLAGS) $(AVR_FXTEST_AUDIO_FLAGS)" \
	--build-property "compiler.c.extra_flags=$(AVR_RELAX_FLAGS) $(AVR_FXTEST_AUDIO_FLAGS)" \
	--build-property "compiler.c.elf.extra_flags=$(AVR_RELAX_FLAGS) $(AVR_LINK_GCSE_FLAGS) -fipa-pta"
AVR_FXTEST_DUNGEON_BUILD_PROPERTIES ?= --build-property "compiler.cpp.extra_flags=$(AVR_FXTEST_CPP_FLAGS) -DCGFX_DUNGEON_DEMO $(AVR_FXTEST_AUDIO_FLAGS)" \
	--build-property "compiler.c.extra_flags=$(AVR_RELAX_FLAGS) $(AVR_FXTEST_AUDIO_FLAGS)" \
	--build-property "compiler.c.elf.extra_flags=$(AVR_RELAX_FLAGS) $(AVR_LINK_GCSE_FLAGS)"
# Music runtime toggle. AUDIO=0 is diagnostic only: no engine flags, and
# the vendored C translation units compile empty. AUDIO=1 enables the compact
# ATMlib2FX backend, and the ring/loop flags must match data/music/*.bin
# (--ring 64 --streaming-loops). Both C and C++ TUs need the same defines
# because the engine is C and the facade is C++.
# Only shipping FX/Mini sketches compile their no-USB main. Device-test
# sketches keep the stock core main so Serial P/F output remains available.
# -fno-gcse compile-wide for shipping C++ (biug.12): measured whole-image
# 29,532 -> 29,408 B program flash, SRAM unchanged 1,905 B; link flag below
# retained so device-test links keep their matched profile.
AVR_SHIPPING_CPP_FLAGS ?= $(AVR_RELAX_FLAGS) -DCGFX_SHIPPING_NO_USB -fno-inline-small-functions -fno-gcse -DCGFX_BATTLE_NO_FACTS -DCGFX_BATTLE_COMPACT_RESULT -DCGFX_DUEL_BATTLE -DCGFX_ARENA_SHIPPING -DCGFX_VM_CART_PROFILE
# Measured on the full FX campaign with AVR GCC 7.3. Keep the Mini and
# diagnostic profiles independent of the FX C++ size experiment.
AVR_FX_SIZE_FLAGS ?= -fno-early-inlining -fno-tree-reassoc -fno-tree-bit-ccp -fno-shrink-wrap -fno-tree-loop-ivcanon
# Playtest comparison only. The regular game cancels a reply on a knockout.
# FAST_TYPE_WIN=1 also cancels it when the first move wins the type contest.
FAST_TYPE_WIN ?= 0
AVR_SHIPPING_BUILD_PROPERTIES ?= --build-property "compiler.cpp.extra_flags=$(AVR_SHIPPING_CPP_FLAGS) $(if $(filter 1,$(AUDIO)),$(AVR_FX_SIZE_FLAGS) $(AVR_AUDIO_FLAGS))$(if $(filter 1,$(FAST_TYPE_WIN)), -DCGFX_FAST_TYPE_WIN=1)" \
	--build-property "compiler.c.extra_flags=$(AVR_RELAX_FLAGS) $(AVR_AUDIO_FLAGS)" \
	--build-property "compiler.c.elf.extra_flags=$(AVR_RELAX_FLAGS) $(AVR_LINK_GCSE_FLAGS) -fipa-pta"
# Mini keeps its original link flags (no FX-only link flag).
AVR_MINI_BUILD_PROPERTIES ?= --build-property "compiler.cpp.extra_flags=$(AVR_SHIPPING_CPP_FLAGS) $(AVR_AUDIO_FLAGS)" \
	--build-property "compiler.c.extra_flags=$(AVR_RELAX_FLAGS) $(AVR_AUDIO_FLAGS)" \
	--build-property "compiler.c.elf.extra_flags=$(AVR_RELAX_FLAGS)"
# Development-only iteration profile.
DEV_CPP_FLAGS ?= $(AVR_SHIPPING_CPP_FLAGS) -DCGFX_DEV
# Audio-enabled duel suite profile reserved for the service/save bead. Like
# every fxtest profile it is audio-off unless AUDIO=1; then it also carries the
# compact diagnostics.
AVR_FXTEST_AUDIO_DUEL_BUILD_PROPERTIES ?= --build-property "compiler.cpp.extra_flags=$(AVR_FXTEST_CPP_FLAGS) -DCGFX_BATTLE_NO_FACTS -DCGFX_BATTLE_COMPACT_RESULT -DCGFX_DUEL_BATTLE $(AVR_FXTEST_AUDIO_FLAGS)" \
	--build-property "compiler.c.extra_flags=$(AVR_RELAX_FLAGS) $(AVR_FXTEST_AUDIO_FLAGS)" \
	--build-property "compiler.c.elf.extra_flags=$(AVR_RELAX_FLAGS) $(AVR_LINK_GCSE_FLAGS)"
# Use the physical application flash limit. Keep 400 B static free as an
# independent guard; it does not measure painted stack.
AVR_FLASH_BUDGET ?= 29696
AVR_STATIC_RAM_BUDGET ?= 2160
BUILD_DIR ?= build
GEN_CACHE_STAMP ?= $(BUILD_DIR)/gen-cache/fingerprint
ARDUINO_BUILD_PATH ?= $(BUILD_DIR)/arduino-build
ARDUINO_BUILD_CACHE_PATH ?= $(BUILD_DIR)/arduino-cache
DIST_DIR ?= dist
FXDATA_BIN ?= $(DIST_DIR)/fxdata.bin
FXDATA_DATA_BIN ?= $(DIST_DIR)/fxdata-data.bin
FXDATA_SAVE_BIN ?= $(DIST_DIR)/fxdata-save.bin
RUN_ELF ?= $(BUILD_DIR)/CreatureGathererFX.ino.elf
RUN_FXPORT ?= d1
RUN_DISPLAY ?= ssd1306
FX_LAYOUT ?= fxlayout.toml
FXDATA_MANIFEST ?= fxdata/generated/manifest.json
FXDATA_DIST_DIR ?= $(DIST_DIR)
# Native cgfx-tools selection is durable project policy, not PATH luck. An
# explicit CGFX_TOOLS (environment or command line) is validated fail-closed;
# otherwise a compatible cgfx-tools on PATH is preferred, and otherwise the
# sibling CreatureGathererTools target/debug (then target/release) build is
# used. tools/resolve-cgfx-tools.sh is the single resolver shared by every
# recipe below and by tools/ensure-generated.sh fingerprinting, so recursive
# makes and the gen cache stamp always execute and record the same binary.
CGFX_TOOLS ?=
export CGFX_TOOLS
CGFX_TOOL_RESOLVER = ./tools/resolve-cgfx-tools.sh
# Prefer the local headless build over the GUI-only /Applications bundle.
# A stale exported ARDENS is replaced unless the caller passed ARDENS=.
ARDENS_HEADLESS ?= $(HOME)/code/arduboy/Ardens/build/Ardens.app/Contents/MacOS/Ardens
ARDENS ?= $(firstword $(wildcard $(ARDENS_HEADLESS)) $(shell command -v Ardens 2>/dev/null))
ifneq ($(origin ARDENS),command line)
  ifeq ($(wildcard $(ARDENS)),)
    ARDENS := $(firstword $(wildcard $(ARDENS_HEADLESS)) $(shell command -v Ardens 2>/dev/null))
  endif
endif
# Emulated serial-capture window. The v3 save suite performs several full
# 4096-byte checkpoint verify/erase cycles, so it needs more emulated time than
# the former 3000 default; raise the window rather than drop device coverage.
FXTEST_MS ?= 12000
# The duel resource suite renders many full frames, so its serial capture needs
# a longer default than the wildcard gate's ordinary suites.
FXTEST_MS_RESOURCES ?= 30000
# The v3 save suite grew boxed-instance-HP publication cuts (jp8.11.14), each
# doing full checkpoint verify/erase cycles, so it needs a longer window than the
# 12000 default. Raise the window rather than drop device coverage.
FXTEST_MS_SAVE ?= 30000
# After reloading, the final journey walks both postgame island chains.
FXTEST_MS_FOSSIL ?= 24000
FXTEST_RAM_BUDGET ?= 2160
FXTEST_BUILD_DIR ?= $(BUILD_DIR)/fxtest
FINAL_GATE_LOG_DIR ?= $(BUILD_DIR)/final-gate
HOST_TEST_BIN ?= $(BUILD_DIR)/tests/host
WORLD_TEST_BIN ?= $(BUILD_DIR)/tests/world
VM_TEST_BIN ?= $(BUILD_DIR)/tests/vm
GENERATED_TEST_BIN ?= $(BUILD_DIR)/tests/generated
MUSIC_TEST_BIN ?= $(BUILD_DIR)/tests/music
MUSIC_CONVERTER_BIN ?= $(BUILD_DIR)/tools/convert-music
MUSIC_SOURCE_DIR ?= data/music/source
MUSIC_THEMES ?= overworld combat victory defeat opening village forest coast marsh ruins exploration \
    shellstone_bay huskfield_village dewcap_grove market_city crystal_cavern fossil_grotto \
    feint_and_pounce reliquary_steps
WORLD_SCRIPT_PROFILE_BIN ?= $(BUILD_DIR)/tools/check-world-script-profile
WORLD_SCRIPT_PROFILE_TEST_BIN ?= $(BUILD_DIR)/tests/world-script-profile
WORLD_SCRIPT_PROFILE_INPUT ?= fxdata/generated/scripts.bin
WORLD_SCRIPT_PROFILE_TEXT ?= fxdata/generated/text.bin
WORLD_SCRIPT_PROFILE_FIELD_SOURCES ?= fxdata/generated/fieldSources.txt
ENCOUNTER_PROFILE_BIN ?= $(BUILD_DIR)/tools/check-encounter-profile
ENCOUNTER_PROFILE_TEST_BIN ?= $(BUILD_DIR)/tests/encounter-profile
PLAYTEST_SAVES_DIR ?= build/playtest-saves
PLAYTEST_SAVES_BIN ?= $(BUILD_DIR)/tools/playtest-saves
HOST_SAVE_SOURCES = tools/save-core/Host.cpp \
	tst/src/FlashBackendFake.cpp \
	src/save/Compaction.cpp \
	src/save/Journal.cpp \
	src/save/SaveFile.cpp \
	src/item/Inventory.cpp
PLAYTEST_SAVES_SOURCES = tools/playtest-saves.cpp $(HOST_SAVE_SOURCES)
ENCOUNTER_PROFILE_INPUT ?= fxdata/data/encounters.txt
RAM_ELF ?= $(BUILD_DIR)/CreatureGathererFX.ino.elf
AVR_NM ?= $(shell command -v avr-nm 2>/dev/null || find "$(HOME)/Library/Arduino15/packages" "$(HOME)/.arduino15/packages" -type f -path '*/tools/avr-gcc/*/bin/avr-nm' -print -quit 2>/dev/null)
AVR_SIZE ?= $(shell command -v avr-size 2>/dev/null || find "$(HOME)/Library/Arduino15/packages" "$(HOME)/.arduino15/packages" -type f -path '*/tools/avr-gcc/*/bin/avr-size' -print -quit 2>/dev/null)

# The five-type duel is the sole battle engine; select it for every build.
CPPFLAGS ?= -I. -DCGFX_DUEL_BATTLE
CXXFLAGS ?= -std=c++17 -w -O0 -g3
TEST_CPPFLAGS = -I tst/host $(BATTLE_AUTO_REPLACE_FLAGS)
TEST_FLAGS = -DTEST
DEBUG_FLAGS = -DDEBUG

help:
	@printf '%s\n' \
		'CreatureGathererFX Make targets:' \
		'  setup    print non-mutating first-run guidance; prerequisite: make' \
		'  doctor   report local tool readiness; prerequisite: tools/doctor.sh' \
		'  gen      package committed/generated FX inputs; prerequisite: cgfx-tools; output: $(DIST_DIR)/fxdata.bin' \
		'  gen-if-needed reuse current generated FX outputs for opt-in demos; stale content regenerates' \
		'  test     run fast host C++ tests; prerequisite: $(CXX); output: $(HOST_TEST_BIN)' \
		'  test-playtest-saves verify host-only playtest save generation, determinism, catalog, and error paths' \
		'  test-playtest-picker verify the local playtest picker/launcher in isolated fixtures' \
		'  playtest-saves generate labeled 32KiB current-version test saves and catalog; output: $(PLAYTEST_SAVES_DIR)' \
		'  test-open-bay regenerate FX data and run native Open Bay content validation (no Node)' \
		'  test-beta-area alias for test-open-bay' \
		'  lure-world-preview optional Node lure-art/gallery export (not part of gen/check)' \
		'  sim-test run the duel kernel parity check; output: node --test tools/tests/duel-kernel-parity_test.mjs' \
		'  testvm   run fast ScriptVM C++ tests; prerequisite: $(CXX); output: $(VM_TEST_BIN)' \
		'  test-world-script-profile validate the event VM script profile guard' \
		'  build    compile Arduboy FX sketch; prerequisite: $(ARDUINO_CLI); output: $(BUILD_DIR)' \
		'  ram      build and report FX flash/RAM plus largest static symbols; prerequisite: $(ARDUINO_CLI), avr-size, avr-nm' \
		'  ram-report report FX flash/RAM from the existing ELF without compiling' \
		'  AUDIO=1  required FX music default (AUDIO=0 for size comparisons only)' \
		'  arena-demo generate FX data, build the opt-in arena+duel firmware, then launch Ardens' \
		'  arena-test alias for arena-demo' \
		'  arena-package build the arena demo and write dist/CreatureGathererFX-ArenaDemo.arduboy (no Ardens)' \
		'  lure-demo  generate FX data, build the opt-in lure-wedge firmware, then launch Ardens' \
		'  dungeon-build  build the opt-in seven-room dungeon demo firmware (no Ardens)' \
		'  dungeon-demo  launch the dungeon demo in Ardens with an isolated save' \
		'  dungeon-smoke  run test_dungeon through Ardens serial capture (requires ARDENS)' \
		'  test-avr-build-budget exercise the fail-closed shipping flash/RAM parser' \
		'  final-gate  run the full check then the shipping RAM report; requires ARDENS' \
		'  suite-report  summarize authoritative suite count and latest gate margins' \
		'  run      launch Ardens with the sketch, FX data, and FX save images; prerequisite: ARDENS' \
		'  dev      regenerate FX data, rebuild with CGFX_DEV, then launch Ardens' \
		'  check    run generation, host tests, VM tests, then optional FX runtime tests' \
		'  test-manifest run permanent generated-artifact tests' \
		'  music-catalog-check validate current generated music streams and catalog' \
		'  test-generated-libs check generated libs against the packed image; prerequisite: $(CXX)' \
		'  test-pack-parity verify equivalent packing layouts with current generated inputs' \
		'  spec     regenerate docs/game-design-spec.html from docs/game-design-spec/*.md' \
		'  test-spec verify the committed design-spec HTML matches its markdown sources' \
		'  test-doctor run permanent setup-diagnostic tests' \
		'  clean-build-artifacts preview generated Arduino cache cleanup; add CLEAN_APPLY=1 to delete' \
		'  test-clean-build-artifacts exercise cleanup safety in isolated build fixtures' \
		'  test-fxtest-ram exercise the fail-closed device ELF static-RAM guard' \
		'  test-contracts run the fast Make/runner contract tests used by push CI' \
		'  fxtest   alias for fxtest-headless; optional checks skip only when ARDENS is unset' \
		'  fxtest-headless  run the 58 default silent FX device sketches through Ardens serial capture; fails without ARDENS' \
		'  fxtest-demo  run the 3 opt-in arena demo FX sketches through Ardens serial capture' \
		'  audio-smoke  run the required AUDIO=1 audio smoke FX sketch through Ardens serial capture' \
		'  fxtest-spike  run one selected FX suite plus stack/readcounter companions; set FXTEST_SPIKE_INO and ARDENS' \
		'  fxtest-build  compile device suites through one persistent stage per flag profile' \
		'                (suite.ino swap); set FXTEST_CLEAN=1 to rebuild from scratch' \
		'  fxtest-compile-all  compile every applicable tst/fxdatatest/*.ino without Ardens' \
		'' \
		'Overrides: CXX, ARDUINO_CLI, CGFX_TOOLS (explicit compatible cgfx-tools path or PATH name; incompatible choices fail closed), FQBN, BUILD_DIR, ARDUINO_BUILD_PATH, ARDUINO_BUILD_CACHE_PATH, DIST_DIR, FXDATA_BIN, ARDENS, FXTEST_MS, FXTEST_RAM_BUDGET, FXTEST_CLEAN, AUDIO, AVR_FLASH_BUDGET, AVR_STATIC_RAM_BUDGET, RUN_ELF, RAM_ELF, AVR_SIZE, AVR_NM, AVR_RELAX_FLAGS, AVR_FXTEST_BUILD_PROPERTIES, AVR_FXTEST_AUDIO_DUEL_BUILD_PROPERTIES, AVR_FXTEST_CPP_FLAGS, AVR_SHIPPING_BUILD_PROPERTIES, AVR_SHIPPING_CPP_FLAGS, DEV_CPP_FLAGS, WORLD_SCRIPT_PROFILE_INPUT, WORLD_SCRIPT_PROFILE_TEXT, WORLD_SCRIPT_PROFILE_FIELD_SOURCES, ARENA_DEMO_BUILD_DIR, ARENA_DEMO_CART_DIR, ARENA_DEMO_CPP_FLAGS, ARENA_DEMO_FLASH_BUDGET, ARENA_PACKAGE, ARENA_PACKAGE_INFO, DUNGEON_DEMO_BUILD_DIR, DUNGEON_DEMO_CART_DIR, DUNGEON_DEMO_CPP_FLAGS, DUNGEON_DEMO_FLASH_BUDGET.'

setup:
	@printf '%s\n' \
		'setup: guidance only; no installs or Arduino configuration changes.' \
		'1. Install g++, make, and arduino-cli with your platform package manager.' \
		'2. Review and run: SETUP_APPLY=1 tools/setup.sh' \
		'3. Verify readiness: make doctor' \
		'For manual setup, see each remedy printed by make doctor.'

doctor:
	@CXX="$(CXX)" ARDUINO_CLI="$(ARDUINO_CLI)" FQBN="$(FQBN)" ARDENS="$(ARDENS)" ./tools/doctor.sh

# Common source files for main tests
TEST_SOURCES = src/lib/Blit.cpp \
	src/lib/Text.cpp \
	src/lib/Type.cpp \
	tst/src/Arduboy2Host.cpp \
	tst/src/ReadData.cpp \
	tst/src/DialogMenu.cpp \
	src/engine/menu/DialogQueue.cpp \
	src/engine/menu/MenuNav.cpp \
	src/engine/menu/MenuV2.cpp \
	src/engine/menu/InventoryMenu.cpp \
	src/engine/menu/CollectionMenu.cpp \
	src/save/SaveController.cpp \
	tst/src/random.cpp \
	tst/src/FlashBackendFake.cpp \
	src/save/SaveFile.cpp \
	src/save/Journal.cpp \
	src/save/Compaction.cpp \
	src/item/Inventory.cpp \
	src/item/KeyItems.cpp \
	src/item/ConsumableDef.cpp \
	src/item/ItemNames.cpp \
	src/creature/Creature.cpp \
	src/player/Player.cpp \
	src/action/Action.cpp \
	src/lib/ListView.cpp \
	src/engine/battle/Resolve.cpp \
	src/engine/battle/BattleSession.cpp \
	src/engine/battle/BattleFlow.cpp \
	src/engine/battle/BattlePresets.cpp \
	src/engine/battle/BattleSetup.cpp \
	src/engine/battle/BattlePresenter.cpp \
	src/engine/battle/BattleMenu.cpp \
	src/engine/battle/BattleFeedback.cpp \
	src/engine/battle/BattleScene.cpp \
	src/engine/arena/ArenaCatalog.cpp \
	src/engine/arena/ArenaNavigation.cpp \
	src/engine/arena/ArenaDemo.cpp \
	src/engine/arena/ArenaShipping.cpp \
	src/engine/arena/ArenaView.cpp \
	src/engine/ModeState.cpp \
	src/engine/world/World.cpp \
	src/engine/world/Encounter.cpp \
	src/engine/world/LureZone.cpp \
	src/engine/world/LureStation.cpp \
	src/engine/world/FieldSource.cpp \
	src/engine/world/StepEvent.cpp \
	src/vm/ScriptVM.cpp \
	src/GameState.cpp \
	src/flags/flag_bit_array.cpp \
	tst/main.cpp

# Legacy-only TUs retired by rhs7.1 (unlisted) and deleted by 7cz9:
# src/engine/battle/{Ai,Damage,Effects}.{hpp,cpp} are gone (archived in
# archive/battle-legacy/src). Resolve.cpp stays: its sideDefeated/canSwitch
# helpers are live in the duel session even though the legacy resolve arms
# were deleted.

# Common source files for VM tests. GiveItem executes against the one shared
# Player bag, so the VM test links the Player/Inventory/key sources plus the
# creature/read-data chain the Player constructor pulls in.
TESTVM_SOURCES = src/lib/random.cpp src/save/SaveFile.cpp src/save/Compaction.cpp src/save/Journal.cpp tst/src/FlashBackendFake.cpp src/vm/ScriptVM.cpp \
	src/engine/menu/DialogQueue.cpp \
	src/item/Inventory.cpp \
	src/item/KeyItems.cpp \
	src/creature/Creature.cpp \
	src/player/Player.cpp \
	src/lib/Type.cpp \
	tst/src/ReadData.cpp \
	tst/src/DialogMenu.cpp \
	src/GameState.cpp \
	src/flags/flag_bit_array.cpp \
	tst/script_tests/action_test.cpp \
	tst/script_tests/main.cpp

# Function to run tests in target-owned output directories.
define run_test
	@mkdir -p "$(dir $(4))"
	$(CXX) $(1) $(CPPFLAGS) $(TEST_CPPFLAGS) $(CXXFLAGS) $(2) $(3) -o "$(4)" && "$(4)"
endef

full: gen build

# AUDIO=1 firmware runs the compact stream contract directly without runtime
# preflight, so validate every packaged song on the host before compiling.
ifeq ($(AUDIO),1)
build: music-catalog-check
endif
ifeq ($(FXTEST_AUDIO),1)
fxtest-build: music-catalog-check
endif

build: world-script-profile-check encounter-packed-profile-check
	@mkdir -p "$(BUILD_DIR)"
	@mkdir -p "$(ARDUINO_BUILD_PATH)/fx"
	@set -eu; \
	log="$(BUILD_DIR)/build.log"; \
	if ARDUINO_BUILD_CACHE_PATH="$(ARDUINO_BUILD_CACHE_PATH)" $(ARDUINO_CLI) compile --fqbn "$(FQBN)" $(AVR_SHIPPING_BUILD_PROPERTIES) --build-path "$(ARDUINO_BUILD_PATH)/fx" --output-dir "$(BUILD_DIR)" . >"$$log" 2>&1; then \
		cat "$$log"; \
	else \
		cat "$$log"; exit 1; \
	fi; \
	./tools/check-avr-build-budget.sh "$$log" "$(AVR_FLASH_BUDGET)" "$(AVR_STATIC_RAM_BUDGET)" FX

# One RAM report body shared by `ram` (builds first) and `ram-report` (reports
# the already-built shipping ELF). final-gate uses ram-report after check so the
# gate does not compile shipping a second time.
define REPORT_RAM
@set -eu; \
elf="$(RAM_ELF)"; \
test -f "$$elf" || { echo "ram: ELF not found at $$elf" >&2; exit 1; }; \
command -v "$(AVR_SIZE)" >/dev/null 2>&1 || { echo "ram: avr-size not found; install Arduino AVR-GCC or set AVR_SIZE=/path/to/avr-size" >&2; exit 1; }; \
command -v "$(AVR_NM)" >/dev/null 2>&1 || { echo "ram: avr-nm not found; install Arduino AVR-GCC or set AVR_NM=/path/to/avr-nm" >&2; exit 1; }; \
size_output=$$("$(AVR_SIZE)" --format=avr --mcu=atmega32u4 "$$elf"); \
printf '%s\n' "$$size_output"; \
flash_bytes=$$(printf '%s\n' "$$size_output" | awk '$$1 == "Program:" {print $$2; exit}'); \
static_bytes=$$(printf '%s\n' "$$size_output" | awk '$$1 == "Data:" {print $$2; exit}'); \
test -n "$$flash_bytes" && test -n "$$static_bytes" || { echo "ram: unable to parse avr-size output" >&2; exit 1; }; \
flash_limit=29696; static_limit=2560; free_bytes=$$((static_limit - static_bytes)); \
printf 'RAM_ELF=%s\nRAM_FLASH_BYTES=%s\nRAM_FLASH_LIMIT=%s\nRAM_STATIC_BYTES=%s\nRAM_STATIC_LIMIT=%s\nRAM_FREE_BYTES=%s\n' \
    "$$elf" "$$flash_bytes" "$$flash_limit" "$$static_bytes" "$$static_limit" "$$free_bytes"; \
echo 'RAM_TOP_SYMBOLS_BEGIN'; \
echo 'address size type name'; \
"$(AVR_NM)" --print-size --size-sort --radix=d "$$elf" | awk '$$3 ~ /^[bBdD]$$/' | tail -15; \
echo 'RAM_TOP_SYMBOLS_END'
endef

ram: build
	$(REPORT_RAM)

# Report flash/static RAM from the ELF already produced by `build` (normally
# the check stage of final-gate). No compile and no build prerequisite.
ram-report:
	$(REPORT_RAM)

mini: AUDIO = 0
mini: world-script-profile-check encounter-packed-profile-check
	@if [ "$(AUDIO)" = "1" ]; then \
		echo "mini: AUDIO=1 is not supported; the ATMlib2FX music runtime is FX-only" >&2; \
		exit 1; \
	fi
	@mkdir -p "$(BUILD_DIR)"
	@mkdir -p "$(ARDUINO_BUILD_PATH)/mini"
	@set -eu; \
	log="$(BUILD_DIR)/mini-build.log"; \
	if ARDUINO_BUILD_CACHE_PATH="$(ARDUINO_BUILD_CACHE_PATH)" $(ARDUINO_CLI) compile --fqbn "$(MINI_FQBN)" $(AVR_MINI_BUILD_PROPERTIES) --build-path "$(ARDUINO_BUILD_PATH)/mini" --output-dir "$(BUILD_DIR)" . >"$$log" 2>&1; then \
		cat "$$log"; \
	else \
		cat "$$log"; exit 1; \
	fi; \
	./tools/check-avr-build-budget.sh "$$log" "$(AVR_FLASH_BUDGET)" "$(AVR_STATIC_RAM_BUDGET)" Mini

# Interactive development run, not a test path: FX suites still execute only
# through fxtest-headless. Data and save images load separately because Ardens
# routes `save=` into its FX save region and a plain `file=` .bin into FX data.
# Every path is passed as `key=value`; a bare path parses as an empty value and
# Ardens reports `Could not open file: ""`.
run: build
	@test -n "$(ARDENS)" || { echo "run: ARDENS is unset; set ARDENS=/path/to/Ardens" >&2; exit 1; }
	@test -x "$(ARDENS)" || { echo "run: Ardens executable not found at $(ARDENS)" >&2; exit 1; }
	@test -f "$(RUN_ELF)" || { echo "run: sketch ELF missing at $(RUN_ELF); run make build" >&2; exit 1; }
	@test -f "$(FXDATA_DATA_BIN)" || { echo "run: FX data image missing at $(FXDATA_DATA_BIN); run make gen" >&2; exit 1; }
	@test -f "$(FXDATA_SAVE_BIN)" || { echo "run: FX save image missing at $(FXDATA_SAVE_BIN); run make gen" >&2; exit 1; }
	"$(ARDENS)" \
	    fxport=$(RUN_FXPORT) display=$(RUN_DISPLAY) \
	    file="$(RUN_ELF)" \
	    file="$(FXDATA_DATA_BIN)" \
	    save="$(FXDATA_SAVE_BIN)"

# Opt-in trainer battle demo. Keeps demo firmware/cart/save isolated from the
# normal development build and launches graphical Ardens directly.
BATTLE_TEST_BUILD_DIR ?= build/trainer-demo
BATTLE_TEST_CART_DIR ?= $(BATTLE_TEST_BUILD_DIR)/isolated
BATTLE_TEST_CPP_FLAGS ?= $(AVR_SHIPPING_CPP_FLAGS) -DCGFX_TRAINER_DEMO
ifeq ($(BATTLE_TEST_SWITCH_DRILL),1)
BATTLE_TEST_CPP_FLAGS += -DCGFX_TRAINER_DEMO_SWITCH_DRILL
endif
ifeq ($(BATTLE_TEST_EXPANSION),1)
BATTLE_TEST_CPP_FLAGS += -DCGFX_TRAINER_DEMO_EXPANSION
endif
ifeq ($(BATTLE_TEST_48),1)
BATTLE_TEST_CPP_FLAGS += -DCGFX_BATTLE_48_SPIKE
endif

.PHONY: battle-test
battle-test: gen
	@test -n "$(ARDENS)" || { echo "battle-test: ARDENS is unset; set ARDENS=/path/to/Ardens" >&2; exit 1; }
	@test -x "$(ARDENS)" || { echo "battle-test: Ardens executable not found at $(ARDENS)" >&2; exit 1; }
	@$(MAKE) --no-print-directory build BUILD_DIR="$(BATTLE_TEST_BUILD_DIR)" AVR_SHIPPING_CPP_FLAGS="$(BATTLE_TEST_CPP_FLAGS)"
	@mkdir -p "$(BATTLE_TEST_CART_DIR)"
	@cp -f "$(FXDATA_DATA_BIN)" "$(BATTLE_TEST_CART_DIR)/fxdata-data.bin"
	@cp -f "$(FXDATA_SAVE_BIN)" "$(BATTLE_TEST_CART_DIR)/fxdata-save.bin"
	"$(ARDENS)" \
	    fxport=$(RUN_FXPORT) display=$(RUN_DISPLAY) \
	    file="$(BATTLE_TEST_BUILD_DIR)/CreatureGathererFX.ino.elf" \
	    file="$(BATTLE_TEST_CART_DIR)/fxdata-data.bin" \
	    save="$(BATTLE_TEST_CART_DIR)/fxdata-save.bin"

# Full interactive loop: fresh FX data, normal sketch, then Ardens. Sequenced
# through a sub-make so `make -j dev` cannot launch before generation finishes.
dev: gen
	@$(MAKE) --no-print-directory run AVR_SHIPPING_CPP_FLAGS="$(DEV_CPP_FLAGS)"

# Opt-in arena demo. Generate the cart, build/report the isolated firmware, copy
# the split FX data/save inputs beside it, then launch Ardens.
ARENA_DEMO_BUILD_DIR ?= build/arena-demo
ARENA_DEMO_CART_DIR ?= $(ARENA_DEMO_BUILD_DIR)/isolated
# Full shipping defaults plus the arena UI and the opt-in duel engine, so the
# arena demo launches the current RPS duel spike from the existing bootstrap.
ARENA_DEMO_CPP_FLAGS ?= $(filter-out -DCGFX_ARENA_SHIPPING -DCGFX_VM_CART_PROFILE,$(AVR_SHIPPING_CPP_FLAGS)) -DCGFX_ARENA_DEMO -DCGFX_DUEL_BATTLE
ARENA_DEMO_FLASH_BUDGET ?= 29184

arena-demo:
	@test -n "$(ARDENS)" || { echo "arena-demo: ARDENS is unset; set ARDENS=/path/to/Ardens" >&2; exit 1; }
	@test -x "$(ARDENS)" || { echo "arena-demo: Ardens executable not found at $(ARDENS)" >&2; exit 1; }
	@$(MAKE) --no-print-directory -j1 gen-if-needed
	@$(MAKE) --no-print-directory ram BUILD_DIR="$(ARENA_DEMO_BUILD_DIR)" AVR_SHIPPING_CPP_FLAGS="$(ARENA_DEMO_CPP_FLAGS)" AVR_FLASH_BUDGET="$(ARENA_DEMO_FLASH_BUDGET)"
	@test -f "$(ARENA_DEMO_BUILD_DIR)/CreatureGathererFX.ino.elf" || { echo "arena-demo: sketch ELF missing from $(ARENA_DEMO_BUILD_DIR)" >&2; exit 1; }
	@test -f "$(FXDATA_DATA_BIN)" || { echo "arena-demo: FX data image missing at $(FXDATA_DATA_BIN); run make gen" >&2; exit 1; }
	@test -f "$(FXDATA_SAVE_BIN)" || { echo "arena-demo: FX save image missing at $(FXDATA_SAVE_BIN); run make gen" >&2; exit 1; }
	@mkdir -p "$(ARENA_DEMO_CART_DIR)"
	@cp -f "$(FXDATA_DATA_BIN)" "$(ARENA_DEMO_CART_DIR)/fxdata-data.bin"
	@cp -f "$(FXDATA_SAVE_BIN)" "$(ARENA_DEMO_CART_DIR)/fxdata-save.bin"
	"$(ARDENS)" \
	    fxport=$(RUN_FXPORT) display=$(RUN_DISPLAY) \
	    file="$(ARENA_DEMO_BUILD_DIR)/CreatureGathererFX.ino.elf" \
	    file="$(ARENA_DEMO_CART_DIR)/fxdata-data.bin" \
	    save="$(ARENA_DEMO_CART_DIR)/fxdata-save.bin"

# Convenience alias for the arena duel spike launch.
arena-test: arena-demo

# Reproducible distributable: build the opt-in arena+duel firmware and zip the
# Arduboy package {info.json, CreatureGathererFX.ino.hex, fxdata.bin}. It is
# non-interactive and never launches Ardens; use arena-demo/arena-test for that.
# Fixed member order, normalised mtimes and `zip -X` keep the archive byte-stable
# across runs on the same toolchain.
ARENA_PACKAGE ?= $(DIST_DIR)/CreatureGathererFX-ArenaDemo.arduboy
ARENA_PACKAGE_INFO ?= tools/arena-demo-info.json

arena-package:
	@$(MAKE) --no-print-directory -j1 gen-if-needed
	@$(MAKE) --no-print-directory ram BUILD_DIR="$(ARENA_DEMO_BUILD_DIR)" AVR_SHIPPING_CPP_FLAGS="$(ARENA_DEMO_CPP_FLAGS)" AVR_FLASH_BUDGET="$(ARENA_DEMO_FLASH_BUDGET)"
	@test -f "$(ARENA_DEMO_BUILD_DIR)/CreatureGathererFX.ino.hex" || { echo "arena-package: sketch hex missing from $(ARENA_DEMO_BUILD_DIR)" >&2; exit 1; }
	@test -f "$(FXDATA_BIN)" || { echo "arena-package: FX cart image missing at $(FXDATA_BIN); run make gen" >&2; exit 1; }
	@set -e; \
	mkdir -p "$(DIST_DIR)"; \
	stage="$$(cd "$$(mktemp -d "$(BUILD_DIR)/arena-package.XXXXXX")" && pwd -P)"; \
	trap 'rm -rf "$$stage"' 0; \
	trap 'exit 1' HUP INT TERM; \
	cp -f "$(ARENA_DEMO_BUILD_DIR)/CreatureGathererFX.ino.hex" "$$stage/CreatureGathererFX.ino.hex"; \
	cp -f "$(FXDATA_BIN)" "$$stage/fxdata.bin"; \
	cp -f "$(ARENA_PACKAGE_INFO)" "$$stage/info.json"; \
	touch -t 200101010000 "$$stage/info.json" "$$stage/CreatureGathererFX.ino.hex" "$$stage/fxdata.bin"; \
	rm -f "$(ARENA_PACKAGE)"; \
	( cd "$$stage" && zip -X -q -9 "$(abspath $(ARENA_PACKAGE))" info.json CreatureGathererFX.ino.hex fxdata.bin ); \
	unzip -l "$(ARENA_PACKAGE)"

# Opt-in lure playtest. Mirrors arena-demo: generate, build the wedge firmware
# into an isolated directory, copy the split FX data/save inputs beside it, then
# launch Ardens. Shipping build is unaffected; the define only sets the boot
# location inside the pocket and seeds the world inventory.
LURE_DEMO_BUILD_DIR ?= build/lure-demo
LURE_DEMO_CART_DIR ?= $(LURE_DEMO_BUILD_DIR)/isolated
LURE_DEMO_CPP_FLAGS ?= $(AVR_SHIPPING_CPP_FLAGS) -DCGFX_LURE_WEDGE
LURE_DEMO_FLASH_BUDGET ?= 29184

lure-demo:
	@test -n "$(ARDENS)" || { echo "lure-demo: ARDENS is unset; set ARDENS=/path/to/Ardens" >&2; exit 1; }
	@test -x "$(ARDENS)" || { echo "lure-demo: Ardens executable not found at $(ARDENS)" >&2; exit 1; }
	@$(MAKE) --no-print-directory -j1 gen-if-needed
	@$(MAKE) --no-print-directory ram BUILD_DIR="$(LURE_DEMO_BUILD_DIR)" AVR_SHIPPING_CPP_FLAGS="$(LURE_DEMO_CPP_FLAGS)" AVR_FLASH_BUDGET="$(LURE_DEMO_FLASH_BUDGET)"
	@test -f "$(LURE_DEMO_BUILD_DIR)/CreatureGathererFX.ino.elf" || { echo "lure-demo: sketch ELF missing from $(LURE_DEMO_BUILD_DIR)" >&2; exit 1; }
	@test -f "$(FXDATA_DATA_BIN)" || { echo "lure-demo: FX data image missing at $(FXDATA_DATA_BIN); run make gen" >&2; exit 1; }
	@test -f "$(FXDATA_SAVE_BIN)" || { echo "lure-demo: FX save image missing at $(FXDATA_SAVE_BIN); run make gen" >&2; exit 1; }
	@mkdir -p "$(LURE_DEMO_CART_DIR)"
	@cp -f "$(FXDATA_DATA_BIN)" "$(LURE_DEMO_CART_DIR)/fxdata-data.bin"
	@cp -f "$(FXDATA_SAVE_BIN)" "$(LURE_DEMO_CART_DIR)/fxdata-save.bin"
	"$(ARDENS)" \
	    fxport=$(RUN_FXPORT) display=$(RUN_DISPLAY) \
	    file="$(LURE_DEMO_BUILD_DIR)/CreatureGathererFX.ino.elf" \
	    file="$(LURE_DEMO_CART_DIR)/fxdata-data.bin" \
	    save="$(LURE_DEMO_CART_DIR)/fxdata-save.bin"


# Opt-in seven-room dungeon demo. Isolated build dir; demo code is gated behind
# CGFX_DUNGEON_DEMO and never touches the campaign save (setup returns before
# SaveController::load). dungeon-build is non-interactive; dungeon-demo mirrors
# arena-demo/lure-demo with an isolated save copy.
DUNGEON_DEMO_BUILD_DIR ?= build/dungeon-demo
DUNGEON_DEMO_CART_DIR ?= $(DUNGEON_DEMO_BUILD_DIR)/isolated
DUNGEON_DEMO_CPP_FLAGS ?= $(AVR_SHIPPING_CPP_FLAGS) -DCGFX_DUNGEON_DEMO
DUNGEON_DEMO_FLASH_BUDGET ?= 29696

dungeon-build:
	@$(MAKE) --no-print-directory ram BUILD_DIR="$(DUNGEON_DEMO_BUILD_DIR)" AVR_SHIPPING_CPP_FLAGS="$(DUNGEON_DEMO_CPP_FLAGS)" AVR_FLASH_BUDGET="$(DUNGEON_DEMO_FLASH_BUDGET)"

dungeon-demo:
	@test -n "$(ARDENS)" || { echo "dungeon-demo: ARDENS is unset; set ARDENS=/path/to/Ardens" >&2; exit 1; }
	@test -x "$(ARDENS)" || { echo "dungeon-demo: Ardens executable not found at $(ARDENS)" >&2; exit 1; }
	@$(MAKE) --no-print-directory -j1 gen-if-needed
	@$(MAKE) --no-print-directory ram BUILD_DIR="$(DUNGEON_DEMO_BUILD_DIR)" AVR_SHIPPING_CPP_FLAGS="$(DUNGEON_DEMO_CPP_FLAGS)" AVR_FLASH_BUDGET="$(DUNGEON_DEMO_FLASH_BUDGET)"
	@test -f "$(DUNGEON_DEMO_BUILD_DIR)/CreatureGathererFX.ino.elf" || { echo "dungeon-demo: sketch ELF missing from $(DUNGEON_DEMO_BUILD_DIR)" >&2; exit 1; }
	@test -f "$(FXDATA_DATA_BIN)" || { echo "dungeon-demo: FX data image missing at $(FXDATA_DATA_BIN); run make gen" >&2; exit 1; }
	@test -f "$(FXDATA_SAVE_BIN)" || { echo "dungeon-demo: FX save image missing at $(FXDATA_SAVE_BIN); run make gen" >&2; exit 1; }
	@mkdir -p "$(DUNGEON_DEMO_CART_DIR)"
	@cp -f "$(FXDATA_DATA_BIN)" "$(DUNGEON_DEMO_CART_DIR)/fxdata-data.bin"
	@cp -f "$(FXDATA_SAVE_BIN)" "$(DUNGEON_DEMO_CART_DIR)/fxdata-save.bin"
	"$(ARDENS)" \
	    fxport=$(RUN_FXPORT) display=$(RUN_DISPLAY) \
	    file="$(DUNGEON_DEMO_BUILD_DIR)/CreatureGathererFX.ino.elf" \
	    file="$(DUNGEON_DEMO_CART_DIR)/fxdata-data.bin" \
	    save="$(DUNGEON_DEMO_CART_DIR)/fxdata-save.bin"

dungeon-smoke:
	@test -n "$(ARDENS)" || { echo "dungeon-smoke: ARDENS is unset; set ARDENS=/path/to/Ardens" >&2; exit 1; }
	@test -x "$(ARDENS)" || { echo "dungeon-smoke: Ardens executable not found at $(ARDENS)" >&2; exit 1; }
	@$(MAKE) --no-print-directory -j1 fxtest-spike FXTEST_SPIKE_INO=tst/fxdatatest/test_dungeon.ino ARDENS="$(ARDENS)"

gen: music-convert gen-data gen-sprites gen-fixtures pack
	@$(MAKE) --no-print-directory -j1 world-script-profile-check
	@./tools/ensure-generated.sh --record . "$(GEN_CACHE_STAMP)" \
	    "$(FX_LAYOUT)" "$(FXDATA_MANIFEST)" "$(FXDATA_DIST_DIR)" \
	    "$(DIST_DIR)" "$(FXDATA_BIN)" "$(FXDATA_DATA_BIN)" "$(FXDATA_SAVE_BIN)"

# Opt-in demos reuse a checked cache; ordinary `make gen` stays forceful.
gen-if-needed:
	@./tools/ensure-generated.sh --ensure . "$(GEN_CACHE_STAMP)" \
	    "$(FX_LAYOUT)" "$(FXDATA_MANIFEST)" "$(FXDATA_DIST_DIR)" \
	    "$(DIST_DIR)" "$(FXDATA_BIN)" "$(FXDATA_DATA_BIN)" "$(FXDATA_SAVE_BIN)" \
	    -- $(MAKE) --no-print-directory -j1 gen

gen-data:
	@set -e; \
	tool="$$($(CGFX_TOOL_RESOLVER) .)"; \
	"$$tool" --project cgfx-project.json; \
	: 'Firmware includes generated headers from src; refresh copies atomically with generation.'; \
	cp -f fxdata/generated/opcodes.hpp src/vm/opcodes.hpp; \
	cp -f fxdata/generated/flags.hpp src/flags/flags.hpp; \
	cp -f fxdata/generated/flag_bit_array.hpp src/flags/flag_bit_array.hpp; \
	cp -f fxdata/generated/flag_bit_array.cpp src/flags/flag_bit_array.cpp; \
	"$$tool" --arena-csv data/arena.csv --arena-output fxdata/generated; \
	"$$tool" --type-table-csv data/typetable.csv --type-table-output fxdata/generated; \
	"$$tool" --consumables-csv data/consumables.csv --consumables-output fxdata/generated; \

gen-fixtures:
	@set -e; \
	tool="$$($(CGFX_TOOL_RESOLVER) .)"; \
	"$$tool" --project cgfx-project.json --emit-fixtures; \
	./tools/emit-rust-teams.sh; \
	./tools/emit-tool-version-stamp.sh

gen-sprites:
	@set -e; \
	tool="$$($(CGFX_TOOL_RESOLVER) .)"; \
	"$$tool" --sprite-config fxsprites.toml

pack: music-convert encounter-profile-check
	@set -e; \
	tool="$$($(CGFX_TOOL_RESOLVER) .)"; \
	mkdir -p "$(BUILD_DIR)" "$(DIST_DIR)"; \
	stage="$$(cd "$$(mktemp -d "$(BUILD_DIR)/cgfx-pack.XXXXXX")" && pwd -P)"; \
	trap 'rm -rf "$$stage"' 0; \
	trap 'exit 1' HUP INT TERM; \
	tar -cf - \
	    --exclude='./.git' --exclude='./.beads' --exclude='./.codex' \
	    --exclude='./.battle-carve-spike' --exclude='./build' --exclude='./dist' \
	    --exclude='./.cache' --exclude='./harness/workspaces' . | tar -xf - -C "$$stage"; \
	"$$tool" --project "$$stage/cgfx-project.json" --pack --layout "$$stage/fxlayout.toml"; \
	mv -f "$$stage/src/fxdata.h" src/fxdata.h; \
	mv -f "$$stage/dist/fxdata.bin" "$(DIST_DIR)/fxdata.bin"; \
	mv -f "$$stage/dist/fxdata-data.bin" "$(DIST_DIR)/fxdata-data.bin"; \
	mv -f "$$stage/dist/fxdata-save.bin" "$(DIST_DIR)/fxdata-save.bin"; \
	./tools/record-fxdata-manifest.sh "$(FX_LAYOUT)" "$(FXDATA_MANIFEST)"; \
	./tools/assert-fxdata-manifest.sh "$(FX_LAYOUT)" "$(FXDATA_MANIFEST)"; \
	"$(ENCOUNTER_PROFILE_BIN)" "$(ENCOUNTER_PROFILE_INPUT)" src/fxdata.h "$(FXDATA_DATA_BIN)"

check: gen test test-playtest-saves test-playtest-picker testvm test-open-bay test-world-script-profile world-script-profile-check test-encounter-profile test-manifest music-catalog-check test-generated-libs test-fxtest-ram test-avr-build-budget verify-generated build
	@$(MAKE) --no-print-directory -j1 fxtest FXTEST_OPTIONAL=1 AUDIO=0
ifneq ($(strip $(ARDENS)),)
	@$(MAKE) --no-print-directory -j1 audio-smoke
endif

# Optional Node art/gallery export for the opt-in lure preview. The packed
# image it writes is a tracked authored input; gen/check/test-open-bay never
# invoke Node.
lure-world-preview:
	@command -v node >/dev/null 2>&1 || { echo "lure-world-preview: node is required for this optional art/gallery export" >&2; exit 1; }
	node tools/export-lure-world-spike.mjs

# Keep the previous target as an alias for existing scripts and Beads.
.PHONY: test-open-bay test-beta-area
test-beta-area: test-open-bay

# Native Open Bay authored-content validation. No Node/npm: make gen and the
# Rust world validator cover contracts, encounters, rewards, roster/assets,
# catalog properties, image parity and station frames.
test-open-bay: gen
	@set -e; \
	tool="$$($(CGFX_TOOL_RESOLVER) .)"; \
	"$$tool" world --project cgfx-project.json --authoring data/world-authoring.json validate

# Final pre-commit gate. Keep the integrated check and shipping RAM report
# sequential even when the caller invokes make with -j. The check stage runs the
# sole shipping build; ram-report reuses that ELF instead of invoking `ram`
# (which would build a second time). Every invocation gets its own run
# directory with a run id, the exact suite selection, profile/flags, packed
# image hash, paired check/RAM logs, and completion status.
final-gate:
	@test "$(AUDIO)" = 1 || { echo "final-gate: FX requires AUDIO=1" >&2; exit 1; }
	@test -n "$(ARDENS)" || { echo "final-gate: ARDENS is unset; set ARDENS=/path/to/Ardens" >&2; exit 1; }
	+@set -eu; \
	run_id="$$(date -u +%Y%m%dT%H%M%SZ)-$$$$"; \
	run="$(FINAL_GATE_LOG_DIR)/$$run_id"; \
	mkdir -p "$$run"; \
	suites="$(FXTEST_DEFAULT_INOS)"; \
	printf '%s\n' $$suites $(FXTEST_AUDIO_SMOKE_INOS) >"$$run/suites.txt"; \
	suite_count=$$(grep -c . "$$run/suites.txt"); \
	if [ -f "$(FXDATA_BIN)" ]; then \
		if command -v sha256sum >/dev/null 2>&1; then sha=$$(sha256sum "$(FXDATA_BIN)" | awk '{print $$1}'); \
		else sha=$$(shasum -a 256 "$(FXDATA_BIN)" | awk '{print $$1}'); fi; \
	else sha=missing; fi; \
	{ \
		echo "RUN_ID=$$run_id"; \
		echo "STARTED_UTC=$$(date -u +%Y-%m-%dT%H:%M:%SZ)"; \
		echo "ARDENS=$(ARDENS)"; \
		echo "FQBN=$(FQBN)"; \
		echo "AUDIO=$(AUDIO)"; \
		echo "BUILD_DIR=$(BUILD_DIR)"; \
		echo "AVR_SHIPPING_CPP_FLAGS=$(AVR_SHIPPING_CPP_FLAGS)"; \
		echo "AVR_FXTEST_CPP_FLAGS=$(AVR_FXTEST_CPP_FLAGS)"; \
		echo "FXDATA_BIN=$(FXDATA_BIN)"; \
		echo "FXDATA_SHA256_INPUT=$$sha"; \
		echo "SUITE_COUNT=$$suite_count"; \
	} >"$$run/run.env"; \
	{ \
		echo "check: $(MAKE) --no-print-directory -j1 check FXTEST_INOS=$$(printf '%s ' $$suites)"; \
		echo "ram: $(MAKE) --no-print-directory -j1 ram-report RAM_ELF=$(RAM_ELF)"; \
	} >"$$run/commands.txt"; \
	ln -sfn "$$run_id" "$(FINAL_GATE_LOG_DIR)/latest"; \
	echo "final-gate: run $$run_id; selected $$suite_count device suites; evidence $$run"; \
	start=$$(date +%s); \
	check_ok=0; \
	if RUN_ID="$$run_id" ./tools/run-logged-command.sh "$$run/check.log" $(MAKE) --no-print-directory -j1 check FXTEST_INOS="$$(printf '%s ' $$suites)"; then check_ok=1; fi; \
	check_seconds=$$(( $$(date +%s) - start )); \
	if [ -f "$(FXDATA_BIN)" ]; then \
		if command -v sha256sum >/dev/null 2>&1; then post_sha=$$(sha256sum "$(FXDATA_BIN)" | awk '{print $$1}'); \
		else post_sha=$$(shasum -a 256 "$(FXDATA_BIN)" | awk '{print $$1}'); fi; \
	else post_sha=missing; fi; \
	echo "FXDATA_SHA256=$$post_sha" >>"$$run/run.env"; \
	ram_ok=0; ram_seconds=0; \
	if [ "$$check_ok" = 1 ]; then \
		start=$$(date +%s); \
		if RUN_ID="$$run_id" ./tools/run-logged-command.sh "$$run/ram.log" $(MAKE) --no-print-directory -j1 ram-report; then ram_ok=1; fi; \
		ram_seconds=$$(( $$(date +%s) - start )); \
	fi; \
	if [ "$$check_ok" = 1 ] && [ "$$ram_ok" = 1 ]; then final_status=PASS; else final_status=FAIL; fi; \
	{ \
		echo "CHECK_SECONDS=$$check_seconds"; \
		echo "RAM_SECONDS=$$ram_seconds"; \
		echo "FINISHED_UTC=$$(date -u +%Y-%m-%dT%H:%M:%SZ)"; \
		echo "STATUS=$$final_status"; \
	} >>"$$run/run.env"; \
	echo "final-gate: $$final_status; run $$run_id (check $${check_seconds}s, ram $${ram_seconds}s)"; \
	test "$$check_ok" = 1 && test "$$ram_ok" = 1

# Compile every applicable device suite without launching Ardens. Use after
# editing a shared tst/fxdatatest/*.hpp or a packed fixture; focused spikes do
# not prove the other suites still compile. Opt-in demos compile in both
# profiles; the audio-only suite is skipped in silent builds where it is a stub.
fxtest-compile-all:
	@$(MAKE) --no-print-directory -j1 fxtest-build FXTEST_INOS="$(if $(filter 1,$(FXTEST_AUDIO)),$(FXTEST_ALL_INOS),$(filter-out $(FXTEST_AUDIO_SMOKE_INOS),$(FXTEST_ALL_INOS)))"

# Authoritative suite/margin summary from the most recent gate check.log (or
# pass SUITE_REPORT_LOG=<path>).
suite-report:
	@./tools/suite-report.sh "$(SUITE_REPORT_LOG)"

verify-generated:
	@if test ! -e "$(FXDATA_DIST_DIR)/fxdata-data.bin" && test ! -e "$(FXDATA_DIST_DIR)/fxdata.bin"; then \
		echo 'verify-generated: image not built; run make gen to build packed FX artifacts'; \
		./tools/assert-fxdata-manifest.sh --skip-image "$(FX_LAYOUT)" "$(FXDATA_MANIFEST)"; \
	else \
		./tools/assert-fxdata-manifest.sh "$(FX_LAYOUT)" "$(FXDATA_MANIFEST)"; \
	fi

test-manifest:
	./tools/tests/fxdata-manifest_test.sh
	./tools/tests/ensure-generated_test.sh
	./tools/tests/resolve-cgfx-tools_test.sh

$(MUSIC_CONVERTER_BIN): tools/convert-music.c
	@mkdir -p "$(dir $@)"
	$(CC) -std=gnu11 -O2 -Wall -Wextra $< -o "$@"

# Convert the immutable tracked C1 sources to the generated D2 packed streams.
# The source directory is separate so an already-converted stream is never
# fed back into the converter; outputs write atomically per theme.
music-convert: $(MUSIC_CONVERTER_BIN)
	@set -e; \
	for theme in $(MUSIC_THEMES); do \
		src="$(MUSIC_SOURCE_DIR)/$$theme.bin"; \
		dst="data/music/$$theme.bin"; \
		test -f "$$src" || { echo "music-convert: missing source $$src" >&2; exit 1; }; \
		tmp="$$dst.tmp.$$$$"; \
		trap 'rm -f "$$tmp"' EXIT HUP INT TERM; \
		"$(MUSIC_CONVERTER_BIN)" "$$src" "$$tmp"; \
		mv -f "$$tmp" "$$dst"; \
		trap - EXIT HUP INT TERM; \
	done

$(MUSIC_TEST_BIN): tst/audio/music_catalog_test.cpp
	@mkdir -p "$(dir $@)"
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< -o "$@"

# Host current-content safety validation: packed D2 stream contract, catalog.tsv
# rows, MusicCatalog.hpp entries and published music_* symbols. Generated
# content checks, default gate and AUDIO=1 builds run it after fresh conversion.
music-catalog-check: $(MUSIC_TEST_BIN) music-convert
	"$(MUSIC_TEST_BIN)" .

# Generated-library integration tests: packed image <-> src/fxdata.h <-> the
# generated sources, plus generated-header drift and text-block framing.
test-generated-libs:
	@mkdir -p "$(dir $(GENERATED_TEST_BIN))"
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tst/generated/generated_libs_test.cpp -o "$(GENERATED_TEST_BIN)"
	"$(GENERATED_TEST_BIN)" . "$(FX_LAYOUT)" src/fxdata.h "$(FXDATA_DIST_DIR)/fxdata-data.bin"
	./tools/tests/generated-libs_test.sh
	./tools/tests/arena-demo-data_test.sh
	./tools/tests/first-unqualified-alias_test.sh

test-world-script-profile:
	@mkdir -p "$(dir $(WORLD_SCRIPT_PROFILE_TEST_BIN))"
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tools/tests/world-script-profile_test.cpp -o "$(WORLD_SCRIPT_PROFILE_TEST_BIN)"
	"$(WORLD_SCRIPT_PROFILE_TEST_BIN)"

$(WORLD_SCRIPT_PROFILE_BIN): tools/check-world-script-profile.cpp src/vm/opcodes.hpp src/flags/flag_bit_array.hpp src/creature/QuestCompanion.hpp
	@mkdir -p "$(dir $@)"
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tools/check-world-script-profile.cpp -o "$@"

# The single event VM always validates the shipped cart: scripts.bin and
# text.bin are re-decoded independently before any AVR build (build/gen/check
# all depend on this; there is no profile bypass left at packet .8).
world-script-profile-check: $(WORLD_SCRIPT_PROFILE_BIN) $(WORLD_SCRIPT_PROFILE_INPUT) $(WORLD_SCRIPT_PROFILE_TEXT) $(WORLD_SCRIPT_PROFILE_FIELD_SOURCES)
	@"$(WORLD_SCRIPT_PROFILE_BIN)" "$(WORLD_SCRIPT_PROFILE_INPUT)" "$(WORLD_SCRIPT_PROFILE_TEXT)" "$(WORLD_SCRIPT_PROFILE_FIELD_SOURCES)"

# Encounter ABI validation. The authored check proves the encounter content
# invariants once at generation; the packed check also proves the published
# src/fxdata.h addresses match the authored bytes in the packed data image, so
# shipping FX and Mini compile only against validated content.
test-encounter-profile: encounter-profile-check
	@mkdir -p "$(dir $(ENCOUNTER_PROFILE_TEST_BIN))"
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tools/tests/encounter-profile_test.cpp -o "$(ENCOUNTER_PROFILE_TEST_BIN)"
	"$(ENCOUNTER_PROFILE_TEST_BIN)"

$(ENCOUNTER_PROFILE_BIN): tools/check-encounter-profile.cpp src/engine/world/Encounter.hpp src/engine/world/Chunk.hpp src/creature/Creature.hpp src/creature/LevelCurve.hpp
	@mkdir -p "$(dir $@)"
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tools/check-encounter-profile.cpp -o "$@"

encounter-profile-check: $(ENCOUNTER_PROFILE_BIN) $(ENCOUNTER_PROFILE_INPUT)
	"$(ENCOUNTER_PROFILE_BIN)" --source "$(ENCOUNTER_PROFILE_INPUT)"

encounter-packed-profile-check: encounter-profile-check src/fxdata.h $(FXDATA_DATA_BIN)
	"$(ENCOUNTER_PROFILE_BIN)" "$(ENCOUNTER_PROFILE_INPUT)" src/fxdata.h "$(FXDATA_DATA_BIN)"

test-doctor:
	./tools/tests/doctor_test.sh

clean-build-artifacts:
	@case "$(CLEAN_APPLY)" in \
		1) ./tools/clean-build-artifacts.sh --apply ;; \
		*) ./tools/clean-build-artifacts.sh ;; \
	esac

test-clean-build-artifacts:
	@./tools/clean-build-artifacts_test.sh

test-fxtest-ram:
	./tools/tests/fxtest-ram_test.sh

test-avr-build-budget:
	./tools/tests/avr-build-budget_test.sh

# Fast, native fake-runner coverage used by push CI. No AVR compile and no
# Ardens launch: the fixtures exercise command selection, strict device
# failures, serial outcomes, and prerequisite ordering.
test-contracts:
	sh tools/tests/make-contract-test.sh
	sh tools/tests/fxtest-runner_test.sh
	bash tools/tests/suite-report_test.sh

# The legacy ordered-turn batch simulator (tools/battle-sim/) was retired after
# the 5-type duel migration; its source and provenance live under
# archive/battle-legacy/. sim-test now always routes to the seeded C++/JS parity
# check that compiles and runs the actual duel kernel
# (src/engine/battle/DuelKernel.hpp) against the canonical mock.
sim-test:
	node --test tools/tests/duel-kernel-parity_test.mjs

.PHONY: test-pack-parity
test-pack-parity:
	./tools/tests/pack-parity_test.sh

# The design spec is generated: edit docs/game-design-spec/*.md, run `make spec`;
# `make test-spec` fails when the committed HTML is out of date.
spec:
	node tools/build-design-spec.mjs

test-spec:
	node tools/build-design-spec.mjs --check

test:
	$(call run_test,,$(TEST_FLAGS),$(TEST_SOURCES),$(HOST_TEST_BIN))
	$(call run_test,-DWORLD_TEST,$(TEST_FLAGS),$(WORLD_TEST_SOURCES),$(WORLD_TEST_BIN))

test-debug:
	$(call run_test,$(DEBUG_FLAGS),$(TEST_FLAGS),$(TEST_SOURCES),$(HOST_TEST_BIN))
	$(call run_test,-DWORLD_TEST,$(TEST_FLAGS),$(WORLD_TEST_SOURCES),$(WORLD_TEST_BIN))

$(PLAYTEST_SAVES_BIN): $(PLAYTEST_SAVES_SOURCES) tools/save-core/Host.hpp src/fxdata.h src/save/SaveFile.hpp src/save/Compaction.hpp src/save/Journal.hpp src/save/StoreRecord.hpp src/flags/flags.hpp
	@mkdir -p "$(dir $@)"
	$(CXX) -DTEST $(CPPFLAGS) $(TEST_CPPFLAGS) $(CXXFLAGS) $(PLAYTEST_SAVES_SOURCES) -o "$@"

playtest-saves: $(PLAYTEST_SAVES_BIN)
	"$(PLAYTEST_SAVES_BIN)" --out "$(PLAYTEST_SAVES_DIR)" --data-bin "$(FXDATA_DATA_BIN)"

test-playtest-saves: $(PLAYTEST_SAVES_BIN)
	PLAYTEST_SAVES_BIN="$(PLAYTEST_SAVES_BIN)" FXDATA_DATA_BIN="$(FXDATA_DATA_BIN)" ./tools/tests/playtest-saves_test.sh

test-playtest-picker: $(PLAYTEST_SAVES_BIN)
	PLAYTEST_SAVES_BIN="$(PLAYTEST_SAVES_BIN)" FXDATA_DATA_BIN="$(FXDATA_DATA_BIN)" ./tools/tests/playtest-picker_test.sh

WORLD_TEST_SOURCES = src/GameState.cpp src/engine/world/World.cpp src/engine/world/Encounter.cpp src/engine/world/LureZone.cpp src/engine/world/LureStation.cpp src/engine/world/FieldSource.cpp src/engine/world/StepEvent.cpp src/item/Inventory.cpp src/item/KeyItems.cpp src/item/ItemNames.cpp src/creature/Creature.cpp src/player/Player.cpp src/lib/Type.cpp src/lib/ListView.cpp src/flags/flag_bit_array.cpp src/save/Compaction.cpp src/save/Journal.cpp src/save/SaveFile.cpp tst/src/FlashBackendFake.cpp tst/src/ReadData.cpp tst/src/random.cpp tst/world_test_main.cpp

testvm:
	$(call run_test,,$(TEST_FLAGS),$(TESTVM_SOURCES),$(VM_TEST_BIN))

testvm-debug:
	$(call run_test,$(DEBUG_FLAGS),$(TEST_FLAGS),$(TESTVM_SOURCES),$(VM_TEST_BIN))

# The default silent selection is the 58 ordinary sketches. The three arena
# demos are optional. The gate runs audio-smoke separately. Use
# fxtest-demo/audio-smoke or an explicit FXTEST_INOS selection.
FXTEST_DEMO_INOS = tst/fxdatatest/test_arenacatalog.ino tst/fxdatatest/test_arenademo.ino tst/fxdatatest/test_arenaview.ino
FXTEST_AUDIO_SMOKE_INOS = tst/fxdatatest/test_readcounter_audio.ino
FXTEST_OPT_IN_INOS = $(FXTEST_DEMO_INOS) $(FXTEST_AUDIO_SMOKE_INOS)
FXTEST_ALL_INOS = $(wildcard tst/fxdatatest/*.ino)
FXTEST_DEFAULT_INOS = $(filter-out $(FXTEST_OPT_IN_INOS),$(FXTEST_ALL_INOS))
FXTEST_INOS ?= $(FXTEST_DEFAULT_INOS)
FXTEST_NAMES = $(basename $(notdir $(FXTEST_INOS)))
# Split instrumented suites keep their companion checks in the spike selection:
# the wildcard targets already pick up every new .ino automatically. The audio
# smoke companion joins a readcounter spike only when AUDIO=1 is enabled.
FXTEST_STACK_INOS = tst/fxdatatest/test_stack.ino tst/fxdatatest/test_stack_arena.ino tst/fxdatatest/test_stack_shop.ino
FXTEST_READCOUNTER_BASE_INOS = tst/fxdatatest/test_readcounter.ino tst/fxdatatest/test_readcounter_battle.ino
FXTEST_READCOUNTER_INOS = $(FXTEST_READCOUNTER_BASE_INOS) $(if $(filter 1,$(FXTEST_AUDIO)),$(FXTEST_AUDIO_SMOKE_INOS))
FXTEST_SPIKE_INO ?=
FXTEST_SPIKE_COMPANIONS = $(if $(filter $(FXTEST_SPIKE_INO),$(FXTEST_READCOUNTER_INOS)),$(FXTEST_READCOUNTER_INOS)) $(FXTEST_STACK_INOS)
FXTEST_SPIKE_INOS = $(sort $(FXTEST_SPIKE_INO) $(FXTEST_SPIKE_COMPANIONS))
# `make check` is the optional path: it may skip device suites when ARDENS is
# unset. Every direct device target is required and rejects a missing runner,
# empty selection, or a nonexistent suite instead of reporting a green run with
# nothing exercised.
FXTEST_OPTIONAL ?= 0

fxtest: fxtest-headless

# Validate the suite selection before any compile or runner launch.
fxtest-selection:
	@test -n "$(strip $(FXTEST_NAMES))" || { echo "fxtest: FXTEST_INOS is empty; select at least one tst/fxdatatest/*.ino suite" >&2; exit 1; }
	@for ino in $(FXTEST_INOS); do \
		test -f "$$ino" || { echo "fxtest: suite not found: $$ino" >&2; exit 1; }; \
		case "$$ino" in *.ino) \
			if [ "$$ino" -ef "tst/fxdatatest/$${ino##*/}" ]; then continue; fi ;; \
		esac; \
		echo "fxtest: suite is outside tst/fxdatatest/*.ino: $$ino" >&2; \
		exit 1; \
	done
	@for ino in $(FXTEST_INOS); do \
		case "$${ino##*/}" in \
			test_readcounter_audio.ino) \
				test "$(FXTEST_AUDIO)" = "1" || { echo "fxtest: test_readcounter_audio requires AUDIO=1; use make audio-smoke" >&2; exit 1; } ;; \
		esac; \
	done

# Early device spike: pair the selected feature suite with the painted stack
# budget suite so increased call depth is caught before the full gate.
fxtest-spike:
	@test -n "$(FXTEST_SPIKE_INO)" || { echo "fxtest-spike: set FXTEST_SPIKE_INO=tst/fxdatatest/test_save.ino (or another suite)" >&2; exit 1; }
	@test -f "$(FXTEST_SPIKE_INO)" || { echo "fxtest-spike: suite not found at $(FXTEST_SPIKE_INO)" >&2; exit 1; }
	@test -n "$(ARDENS)" || { echo "fxtest-spike: ARDENS is unset; set ARDENS=/path/to/Ardens" >&2; exit 1; }
	@$(MAKE) --no-print-directory -j1 fxtest-headless FXTEST_INOS="$(FXTEST_SPIKE_INOS)"

# Separate selections outside the 58 silent harnesses.
fxtest-demo:
	@test -n "$(ARDENS)" || { echo "fxtest-demo: ARDENS is unset; set ARDENS=/path/to/Ardens" >&2; exit 1; }
	@$(MAKE) --no-print-directory -j1 fxtest-headless FXTEST_INOS="$(FXTEST_DEMO_INOS)"

# Optional extended Ardens pass through the first rewind of each active new score.
ifeq ($(AUDIO_SOAK),1)
AVR_FXTEST_CPP_FLAGS += -DCGFX_AUDIO_SOAK
endif
audio-smoke:
	@test -n "$(ARDENS)" || { echo "audio-smoke: ARDENS is unset; set ARDENS=/path/to/Ardens" >&2; exit 1; }
	@$(MAKE) --no-print-directory -j1 fxtest-headless AUDIO=1 FXTEST_INOS="$(FXTEST_AUDIO_SMOKE_INOS)" $(if $(filter 1,$(AUDIO_SOAK)),FXTEST_MS=800000)

fxtest-headless:
	@if [ -z "$(ARDENS)" ] && [ "$(FXTEST_OPTIONAL)" = "1" ]; then \
		echo "fxtest-headless: SKIPPED (optional check path; set ARDENS=/path/to/Ardens to run serial device tests)"; \
	else \
		$(MAKE) --no-print-directory -j1 fxtest-headless-preflight && \
		$(MAKE) --no-print-directory -j1 fxtest-build && \
		$(MAKE) --no-print-directory -j1 fxtest-run; \
	fi

# Retained as an alias for callers that used the previous preflight target.
fxtest-preflight: fxtest-headless-preflight

fxtest-headless-preflight:
	@test -n "$(ARDENS)" || { echo "fxtest-headless: ARDENS is unset; set ARDENS=/path/to/Ardens to run required serial device tests" >&2; exit 1; }
	@test -x "$(ARDENS)" || { echo "fxtest-headless: Ardens executable not found at $(ARDENS); build headless Ardens or set ARDENS=/path/to/Ardens" >&2; exit 1; }
	@test -f "$(FXDATA_BIN)" || { echo "fxtest-headless: FX data image missing at $(FXDATA_BIN); run make gen or set FXDATA_BIN=/path/to/fxdata.bin" >&2; exit 1; }
	@strings "$(ARDENS)" | grep -Fxq captureserial || { echo "fxtest-headless: BLOCKED (Ardens at $(ARDENS) lacks captureserial; install or build a headless-capable Ardens; the installed 0.24.4 bundle is incompatible)" >&2; exit 2; }

# One persistent Arduino build stage per flag profile, with a stable sketch
# path (suite.ino) whose content is swapped per suite. arduino-cli reuses the
# shared src/ objects within a stage, so each suite only recompiles the sketch
# TU and relinks (~1.4-2.3 s) instead of rebuilding the ~60 shared TUs
# (~9.7 s). The sketch path must stay stable: arduino-cli full-rebuilds when
# the sketch path changes. Stage inputs are re-copied once per profile per run
# (staleness is content-based, so unchanged inputs keep their objects). Keeping
# the stage's build/ directory is what makes repeat runs incremental; set
# FXTEST_CLEAN=1 to wipe the profile stages for a from-scratch audit build.
fxtest-build: fxtest-selection
	@set -e; \
	if [ "$(FXTEST_CLEAN)" = "1" ]; then rm -rf "$(FXTEST_BUILD_DIR)/profiles"; fi; \
	refreshed=" "; \
	for ino in $(FXTEST_NAMES); do \
		case "$$ino" in \
			test_battle_duel|test_beta_area|test_beta_area_refusals|test_duel_session|test_duel_resources|test_duel_ui|test_duel_ui2|test_duel_rasters|test_stack|test_stack_arena|test_stack_shop|test_win_exp|test_lure_station|test_field_source|test_shop|test_arena|test_growth|test_two_area_reads) profile=duel ;; \
			test_dungeon) profile=dungeon ;; \
			test_two_area_prod|test_two_area_stack|test_starter_journey|test_shellstone_journey|test_shellstone_rematch|test_captain_rematches|test_club_trials|test_huskfield_journey|test_dewcap_journey|test_crystal_journey|test_market_journey|test_fossil_journey|test_market_shop|test_market_arena|test_field_prod|test_lure_chain) profile=prod ;; \
			*) profile=default ;; \
		esac; \
		stage="$(FXTEST_BUILD_DIR)/profiles/$$profile/suite"; \
		case "$$refreshed" in *" $$profile "*) ;; *) \
			rm -rf "$$stage/src" "$$stage/harness" "$$stage/generated" "$$stage/fxdata"; \
			rm -f "$$stage"/*.hpp; \
			mkdir -p "$$stage"; \
			cp -R src "$$stage/src"; \
			cp tst/fxdatatest/*.hpp "$$stage/"; \
			cp -R tst/fxdatatest/harness "$$stage/harness"; \
			cp tst/fxdatatest/generated/*.hpp "$$stage/"; \
			cp fxdata/generated/arena_demo_ids.hpp "$$stage/arena_demo_ids.hpp"; \
			mkdir -p "$$stage/fxdata/generated"; \
			cp fxdata/generated/arena_demo_ids.hpp "$$stage/fxdata/generated/arena_demo_ids.hpp"; \
			mkdir -p "$$stage/generated"; \
			for fixture in tst/fxdatatest/generated/*.hpp; do \
				name="$$(basename "$$fixture")"; \
				printf '#include "../%s"\n' "$$name" > "$$stage/generated/$$name"; \
			done; \
			refreshed="$$refreshed$$profile "; \
		;; esac; \
		outdir="$(FXTEST_BUILD_DIR)/$$ino/output"; \
		mkdir -p "$$outdir"; \
		cp -f "tst/fxdatatest/$$ino.ino" "$$stage/suite.ino"; \
		echo $$ino; \
		if [ "$$profile" = "duel" ]; then \
		    ARDUINO_BUILD_CACHE_PATH="$(ARDUINO_BUILD_CACHE_PATH)" $(ARDUINO_CLI) compile --fqbn "$(FQBN)" \
		        $(AVR_FXTEST_DUEL_BUILD_PROPERTIES) \
		        --build-path "$$stage/build" --output-dir "$$stage/output" "$$stage/suite.ino"; \
		elif [ "$$profile" = "dungeon" ]; then \
		    ARDUINO_BUILD_CACHE_PATH="$(ARDUINO_BUILD_CACHE_PATH)" $(ARDUINO_CLI) compile --fqbn "$(FQBN)" \
		        $(AVR_FXTEST_DUNGEON_BUILD_PROPERTIES) \
		        --build-path "$$stage/build" --output-dir "$$stage/output" "$$stage/suite.ino"; \
		elif [ "$$profile" = "prod" ]; then \
		    ARDUINO_BUILD_CACHE_PATH="$(ARDUINO_BUILD_CACHE_PATH)" $(ARDUINO_CLI) compile --fqbn "$(FQBN)" \
		        $(AVR_FXTEST_PROD_BUILD_PROPERTIES) \
		        --build-path "$$stage/build" --output-dir "$$stage/output" "$$stage/suite.ino"; \
		else \
		    ARDUINO_BUILD_CACHE_PATH="$(ARDUINO_BUILD_CACHE_PATH)" $(ARDUINO_CLI) compile --fqbn "$(FQBN)" \
		        $(AVR_FXTEST_BUILD_PROPERTIES) \
		        --build-path "$$stage/build" --output-dir "$$stage/output" "$$stage/suite.ino"; \
		fi; \
		cp -f "$$stage/output/suite.ino.hex" "$$outdir/$$ino.ino.hex"; \
		cp -f "$$stage/build/suite.ino.elf" "$$outdir/$$ino.ino.elf"; \
		./tools/check-fxtest-ram.sh "$$outdir/$$ino.ino.elf" "$(AVR_SIZE)" "$(FXTEST_RAM_BUDGET)" "$$ino"; \
	done

fxtest-run: fxtest-selection
	@test -n "$(ARDENS)" || { echo "fxtest-run: ARDENS is unset; set ARDENS=/path/to/Ardens" >&2; exit 1; }
	@test -x "$(ARDENS)" || { echo "fxtest-run: Ardens executable not found at $(ARDENS)" >&2; exit 1; }
	@failed=0; \
	for name in $(FXTEST_NAMES); do \
		stage="$(FXTEST_BUILD_DIR)/$$name"; \
		echo "=== $$name ==="; \
		if ! cp -f "$(FXDATA_BIN)" "$$stage/fxdata.bin"; then \
			echo "$$name: FAIL (cannot stage FX data image)"; \
			failed=1; \
			continue; \
		fi; \
		ms="$(FXTEST_MS)"; \
		if [ "$$name" = "test_fossil_journey" ]; then ms="$(FXTEST_MS_FOSSIL)"; fi; \
		if [ "$$name" = "test_duel_resources" ]; then ms="$(FXTEST_MS_RESOURCES)"; fi; \
		if [ "$$name" = "test_save" ] || [ "$$name" = "test_starter_journey" ]; then ms="$(FXTEST_MS_SAVE)"; fi; \
		if [ "$$name" = "test_save_cuts" ]; then ms="$(FXTEST_MS_SAVE)"; fi; \
		if [ "$$name" = "test_collection" ]; then ms="$(FXTEST_MS_SAVE)"; fi; \
		if out="$$($(ARDENS) captureserial=$$ms fxport=d1 display=ssd1306 file=$$stage/output/$$name.ino.hex file=$$stage/fxdata.bin 2>&1)"; then \
			runner_status=0; \
		else \
			runner_status=$$?; \
		fi; \
		printf '%s\n' "$$out"; \
		normalized_out="$$(printf '%s\n' "$$out" | tr -d '\r')"; \
		if [ -z "$$out" ]; then \
			echo "$$name: FAIL (no serial: crash, hang, or ROM not loaded)"; \
			failed=1; \
		elif printf '%s\n' "$$normalized_out" | grep -qx 'F'; then \
			echo "$$name: FAIL"; \
			failed=1; \
		elif [ "$$runner_status" -ne 0 ]; then \
			echo "$$name: FAIL (Ardens exited $$runner_status)"; \
			failed=1; \
		elif ! printf '%s\n' "$$normalized_out" | grep -qx 'P'; then \
			echo "$$name: FAIL (missing P/F marker; capture may be truncated, raise FXTEST_MS)"; \
			failed=1; \
		else \
			counts="$$(printf '%s\n' "$$normalized_out" | awk -v suite="$$name" '\
				{ \
					if (index($$0, " PASSED=") == 0) next; \
					summaries++; \
					if (index($$0, suite " PASSED=") != 1) next; \
					rest = substr($$0, length(suite) + 9); \
					if (split(rest, parts, " ") != 2) next; \
					if (parts[1] == "" || parts[1] ~ /[^0-9]/) next; \
					if (index(parts[2], "FAILED=") != 1) next; \
					failed_count = substr(parts[2], 8); \
					if (failed_count == "" || failed_count ~ /[^0-9]/) next; \
					passed = parts[1]; valid = 1 \
				} \
				END { if (summaries != 1 || !valid) exit 1; print passed, failed_count }' || true)"; \
			if [ -z "$$counts" ]; then \
				echo "$$name: FAIL (missing matched suite result or counts; duplicate/contradictory summary rejected)"; \
				failed=1; \
			else \
				passed="$${counts%% *}"; \
				failed_checks="$${counts#* }"; \
				if [ "$$failed_checks" -ne 0 ]; then \
					echo "$$name: FAIL ($$failed_checks failed checks)"; \
					failed=1; \
				elif [ "$$passed" -le 0 ]; then \
					echo "$$name: FAIL (zero executed checks)"; \
					failed=1; \
				else \
					echo "$$name: PASS"; \
				fi; \
			fi; \
		fi; \
	done; \
	test "$$failed" -eq 0

new-fxtest:
	@set -e; \
	name="$(NAME)"; \
	test -n "$$name" || { echo "new-fxtest: NAME is required" >&2; exit 1; }; \
	case "$$name" in *[!A-Za-z0-9_]* ) echo "new-fxtest: NAME must use only letters, digits, and underscores" >&2; exit 1;; esac; \
	header="tst/fxdatatest/$${name}_test.hpp"; \
	sketch="tst/fxdatatest/test_$${name}.ino"; \
	test ! -e "$$header" && test ! -e "$$sketch" || { echo "new-fxtest: $$name already exists" >&2; exit 1; }; \
	sed "s/@NAME@/$$name/g" tst/fxdatatest/harness/fxtest-suite.hpp.in > "$$header"; \
	sed "s/@NAME@/$$name/g" tst/fxdatatest/harness/test_fxtest.ino.in > "$$sketch"; \
	echo "new-fxtest: created $$header and $$sketch"

include tools/save-editor/editor.mk
