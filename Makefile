CXX ?= c++
PYTHON ?= python3
MANAGER ?= ../manager
PHONE ?= ../mobile-app
PUBLIC_KEY ?= release/SportHUD-G30.pem
VERSION ?= 1.1.1
SEQUENCE ?= 5
OUT ?= dist
PACKAGE ?= $(OUT)/SportHUD-$(VERSION).nbt
HEADERS := $(wildcard src/*.hpp) src/settings.inc
FLAGS := -std=c++11 -Wall -Wextra -Werror -Isrc
OPENSSL_FLAGS ?= -lcrypto -lz
SUPRA ?= ../supra
QNX_DIR ?= build/qnx

# The same Makefile travels with the staged sources to the QNX SDK.
.PHONY: manager standalone both
ifneq ($(wildcard art.hpp),)
QCC ?= qcc
ARMFLAGS := -O2 -Wall -D_QNX_SOURCE -Wc,-std=gnu++0x -march=armv7-a -mfpu=vfpv3 -mfloat-abi=softfp
QNX_CXX := $(QCC) -Vgcc_ntoarmv7le_cpp $(ARMFLAGS) -fno-rtti
COMMON := channel.hpp telemetry.hpp session.hpp diagnostics.hpp producers.hpp recovery_log.hpp
FRAMEWORKS := lib/libAppFramework.A.so lib/libCoreFramework.A.so

manager: app sport-hud
standalone: libSportHUD.so sport-hud hud-check
both: manager standalone

app: main.cpp bridge.hpp settings.inc layouts.hpp $(COMMON)
	$(QNX_CXX) -fno-exceptions -Wl,-E main.cpp -lang-c++ -o $@
	ntoarm-strip $@
	ntoarm-nm -D $@ | grep ' T kdMain'

probe: probe.cpp app
	$(QNX_CXX) -fno-exceptions probe.cpp -lang-c++ -o $@
	ntoarm-strip $@

libSportHUD.so: app.cpp framework.hpp layouts.hpp $(COMMON) $(FRAMEWORKS)
	$(QCC) -Vgcc_ntoarmv7le_gpp $(ARMFLAGS) -Isrc -I. -fPIC -shared \
	    -Wl,-soname,libSportHUD.so app.cpp $(FRAMEWORKS) -lang-c++ -Wl,--allow-shlib-undefined -o $@
	ntoarm-strip $@
	ntoarm-nm -D $@ | grep ' D pluginAppInfo'

hud-check: check.cpp lib/libcrypto.so.2
	$(QNX_CXX) -fno-exceptions check.cpp lib/libcrypto.so.2 -lsocket -lang-c++ -o $@
	ntoarm-strip $@

$(FRAMEWORKS) lib/libcrypto.so.2:
	@echo "Standalone needs the HMI and crypto libraries. Run make prepare with FRAMEWORK_DIR." >&2; exit 1

sport-hud: player.cpp render.cpp render.hpp hud_link.hpp art.hpp $(COMMON) lib/libscreen.so \
           $(wildcard src/cluster/*/*.hpp src/cluster/video/*cpp src/cluster/video/native/*)
	$(QNX_CXX) -Isrc -I. -DNBT_CLUSTER_PROFILE_G30 player.cpp render.cpp src/cluster/video/supervisor.cpp \
	    -Llib -lscreen -lsocket -lang-c++ -lm -Wl,-rpath,/lib:/usr/lib -o $@
	ntoarm-strip $@
else

.PHONY: test check-package check-phone previews
test: build/test-bridge build/test-hud build/host-app build/test-recovery
	@set -e; tmp=$$(mktemp -d build/test.XXXXXXXX); \
	trap 'rm -rf "$$tmp"' EXIT; \
	build/test-bridge "$$tmp"; \
	(cd "$$tmp" && ../test-recovery)
	$(PYTHON) -m unittest discover -s tests -p 'test_*.py'
	build/test-hud

build/test-recovery: tests/test_recovery.cpp $(HEADERS) | build
	$(CXX) $(FLAGS) $(CXXFLAGS) -UNDEBUG $< $(LDFLAGS) -o $@

build/test-hud: tests/test_hud.cpp renderer/hud_link.hpp src/diagnostics.hpp | build
	$(CXX) $(FLAGS) $(CXXFLAGS) -Irenderer -UNDEBUG $< $(LDFLAGS) -o $@

build:
	mkdir -p $@

build/host-app: src/main.cpp $(HEADERS) | build
	$(CXX) $(FLAGS) $(CXXFLAGS) $< $(LDFLAGS) -o $@

build/test-bridge: tests/test_bridge.cpp tests/logic_test.hpp $(HEADERS) | build
	$(CXX) $(FLAGS) $(CXXFLAGS) -UNDEBUG $< $(LDFLAGS) -o $@

build/test-package: tests/test_package.cpp $(HEADERS) $(MANAGER)/build/libnbt-verify.a | build
	$(CXX) $(FLAGS) $(CXXFLAGS) -UNDEBUG -I"$(MANAGER)/include" $< \
		"$(MANAGER)/build/libnbt-verify.a" $(LDFLAGS) $(OPENSSL_FLAGS) -o $@

check-package: build/test-package
	"$(MANAGER)/build/nbt-verify" "$(PACKAGE)" "$(PUBLIC_KEY)" sport-hud g30-2111-b28
	@set -e; tmp=$$(mktemp -d build/check.XXXXXXXX); \
	trap 'rm -rf "$$tmp"' EXIT; \
	(cd "$$tmp" && "$(CURDIR)/build/test-package" "$(abspath $(PACKAGE))" \
	    "$(abspath $(PUBLIC_KEY))" $(if $(PREVIOUS),"$(abspath $(PREVIOUS))")); \
	if test -n "$(COMPARE)"; then \
	    cmp "$$tmp/app" "$(COMPARE)/app"; \
	    cmp "$$tmp/assets/sport-hud" "$(COMPARE)/sport-hud"; \
	fi

check-phone:
	node --experimental-transform-types tests/check_phone.mjs "$(abspath $(PHONE))" \
	    "$(PUBLIC_KEY)" "$(PACKAGE)" "47df a308 cf2f 1c97" "$(VERSION)" "$(SEQUENCE)"

build/preview: tests/preview.cpp renderer/render.cpp renderer/render.hpp src/telemetry.hpp build/qnx/art.hpp
	$(CXX) $(FLAGS) $(CXXFLAGS) -Irenderer -Ibuild/qnx -Ibuild/qnx/src -DNBT_CLUSTER_PROFILE_G30 \
	    tests/preview.cpp renderer/render.cpp $(LDFLAGS) -o $@

previews: build/preview
	@set -e; for pair in 0:classic 2:g-meter 3:output 4:warm-up 5:shift 7:m-view; do \
	    name=$${pair#*:}; layout=$${pair%:*}; \
	    build/preview 4650 8 6000 5000 build/$$name.ppm "$$layout" 89 92 340 424 -291; \
	    magick build/$$name.ppm -strip docs/$$name.png; \
	done

.PHONY: prepare probe package-manager package-standalone
prepare:
	$(PYTHON) tools/prepare.py --supra "$(SUPRA)" --font "$(FONT)" --screen "$(SCREEN)" \
	    $(if $(FRAMEWORK_DIR),--framework-dir "$(FRAMEWORK_DIR)")

manager standalone both probe:
	$(MAKE) -C "$(QNX_DIR)" $@

package-manager:
	@test -n "$(KEY)" || { echo "Set KEY to an external private signing key." >&2; exit 1; }
	$(PYTHON) tools/package.py --manager "$(MANAGER)" --key "$(KEY)" --public-key "$(PUBLIC_KEY)" \
	    --bin-dir "$(QNX_DIR)" --out "$(OUT)" --version "$(VERSION)" --sequence "$(SEQUENCE)"

package-standalone:
	$(PYTHON) tools/standalone.py --bin-dir "$(QNX_DIR)" --out "$(OUT)" --version "$(VERSION)"
endif
