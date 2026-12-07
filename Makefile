# Shortcuts, in the dev container, on Linux and on macOS. See README.md.
PRESET ?= unix-debug
# Without the "Entering directory" lines of the builds inside.
MAKEFLAGS += --no-print-directory
APP = ./build/$(PRESET)/farm

# The controller: the image it splits, its port, about how many squares, and
# how long a worker waits for each, at random between the two, in milliseconds.
SCENE ?= images/example.png
PORT ?= 24600
TILES ?= 300
MIN_WAIT ?= 1000
MAX_WAIT ?= 3000

# A worker: the controller's address, its group and its student's GitHub login.
CONTROLLER ?= localhost:24600
GROUP ?=
LOGIN ?=

.PHONY: build run test clean controller worker

build:
	cmake --preset $(PRESET)
	cmake --build --preset $(PRESET)

# A whole farm on this machine: a controller and four workers, with short waits.
run: build
	$(APP) demo --scene "$(SCENE)" --tiles $(TILES) --workers 4 --min-wait 50 --max-wait 250

test: build
	ctest --preset $(PRESET)

clean:
	rm -rf build/$(PRESET)

controller: build
	$(APP) controller --scene "$(SCENE)" --port $(PORT) --tiles $(TILES) --min-wait $(MIN_WAIT) --max-wait $(MAX_WAIT)

worker: build
	$(APP) worker --controller "$(CONTROLLER)" --group "$(GROUP)" --login "$(LOGIN)"
