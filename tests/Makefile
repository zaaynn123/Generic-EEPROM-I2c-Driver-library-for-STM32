# Host build of the driver plus its tests. Usage: make -C tests

CC      ?= gcc
CFLAGS  ?= -std=c99 -Wall -Wextra -Werror -Wconversion -Wno-sign-conversion -O2 -g
SAN     ?= -fsanitize=address,undefined -fno-omit-frame-pointer
SRC      = ../Src/eepromProtocolHandler.c ../Src/eepromCommandHandler.c test_eeprom.c
INC      = -Ihal_stub -I../Inc

.PHONY: all test clean

all: test

test: test_eeprom
	./test_eeprom

test_eeprom: $(SRC) $(wildcard ../Inc/*.h) hal_stub/main.h
	$(CC) $(CFLAGS) $(SAN) $(INC) $(SRC) -o $@

clean:
	rm -f test_eeprom
