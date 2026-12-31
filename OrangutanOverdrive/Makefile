CXX ?= g++
SRC := src/main.cpp
COMMON := -std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter

.PHONY: host brick package clean

host:
	mkdir -p build/host
	$(CXX) $(COMMON) $$(pkg-config --cflags sdl2) $(SRC) -o build/host/orangutan-overdrive $$(pkg-config --libs sdl2)

brick:
	mkdir -p build/arm64
	PKG_CONFIG_LIBDIR=/usr/lib/aarch64-linux-gnu/pkgconfig:/usr/share/pkgconfig \
	aarch64-linux-gnu-g++ $(COMMON) -I/usr/include/SDL2 $(SRC) -o build/arm64/orangutan-overdrive \
	-L/usr/lib/aarch64-linux-gnu -lSDL2 -pthread

package: brick
	mkdir -p build/pak/Tools/tg5040/OrangutanOverdrive.pak dist
	cp build/arm64/orangutan-overdrive build/pak/Tools/tg5040/OrangutanOverdrive.pak/
	cp Tools/tg5040/OrangutanOverdrive.pak/launch.sh build/pak/Tools/tg5040/OrangutanOverdrive.pak/
	cd build/pak && zip -qr ../../dist/OrangutanOverdrive-NextUI.zip Tools

clean:
	rm -rf build dist
