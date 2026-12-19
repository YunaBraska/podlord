.PHONY: build test run check package

BUILD = ../podlord-native-build

build:
	cmake -S native -B $(BUILD) -DCMAKE_PREFIX_PATH="$${CMAKE_PREFIX_PATH:-/opt/homebrew}" \
		-DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
	cmake --build $(BUILD) --target podlord-native --parallel 4

test: build
	cmake --build $(BUILD) --parallel 4
	ctest --test-dir $(BUILD) --output-on-failure

run: build
	$(BUILD)/podlord-native.app/Contents/MacOS/podlord-native --profile "$(CURDIR)/$(BUILD)/local-profile"

check:
	sh scripts/test-native.sh

package:
	sh scripts/check-native-macos-package.sh "$(CURDIR)/dist/local-$$(uuidgen)"
