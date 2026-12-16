# spec: DEVELOPING.md -- make delegates the local build and installation to CMake.
.PHONY: all test clean check-dirs
.NOTPARALLEL:

all: check-dirs
	@case "$$AVXEMU_RECAULK_PREFIX" in /*) ;; *) echo "Set AVXEMU_RECAULK_PREFIX to an absolute Recaulk prefix" >&2; exit 1;; esac
	@set -e; for d in obj out; do \
		if [ ! -d "$$d" ]; then mkdir "$$d"; touch "$$d/.avxemu-build"; fi; \
	done
	cmake -S . -B obj -G "Unix Makefiles" -DCMAKE_MAKE_PROGRAM=/usr/bin/make \
		-DCMAKE_DISABLE_FIND_PACKAGE_MavericksShipyard=TRUE \
		-DAVXEMU_STANDALONE=ON -DAVXEMU_RECAULK_PREFIX="$$AVXEMU_RECAULK_PREFIX"
	cmake --build obj
	unset DESTDIR; cmake --install obj --prefix "$$PWD/out"

test: all
	ctest --test-dir obj --output-on-failure --no-tests=error

check-dirs:
	@if [ -d out ] && [ ! -L out ]; then \
		links=$$(find out -type l -print) || exit 1; \
		if [ -n "$$links" ]; then echo "Refusing symlinks inside out/" >&2; exit 1; fi; \
	fi
	@for d in obj out; do \
		mark="$$d/.avxemu-build"; \
		if [ -L "$$d" ] || [ -L "$$mark" ] || { [ -e "$$d" ] && [ ! -f "$$mark" ]; }; then \
			echo "Refusing to modify $$d. Use a checkout with free obj/ and out/ paths." >&2; exit 1; \
		fi; \
	done

clean: check-dirs
	rm -rf obj out
