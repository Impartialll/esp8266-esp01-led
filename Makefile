ENV ?= esp07
PORT ?= $(shell ls /dev/ttyUSB* 2>/dev/null | head -1)

.PHONY: all build upload monitor clean

all: build

build:
	pio run -e $(ENV)

upload:
	pio run -e $(ENV) --target upload $(if $(PORT),--upload-port $(PORT),)

monitor:
	pio device monitor -e $(ENV) $(if $(PORT),--port $(PORT),)

upload-monitor: upload monitor

clean:
	pio run -e $(ENV) --target clean
