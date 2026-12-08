CC = gcc
CFLAGS = -Wall -Wextra -O2 -std=c11

ifeq ($(OS),Windows_NT)
    LDFLAGS = -lws2_32
    EXT = .exe
else
    LDFLAGS =
    EXT =
endif

all: ids_engine$(EXT) ecu_simulator$(EXT) attack_simulator$(EXT)

ids_engine$(EXT): src/ids_engine.c src/can_bus_hal.c
	$(CC) $(CFLAGS) src/ids_engine.c src/can_bus_hal.c -o ids_engine$(EXT) $(LDFLAGS)

ecu_simulator$(EXT): src/ecu_simulator.c src/can_bus_hal.c
	$(CC) $(CFLAGS) src/ecu_simulator.c src/can_bus_hal.c -o ecu_simulator$(EXT) $(LDFLAGS)

attack_simulator$(EXT): src/attack_simulator.c src/can_bus_hal.c
	$(CC) $(CFLAGS) src/attack_simulator.c src/can_bus_hal.c -o attack_simulator$(EXT) $(LDFLAGS)

clean:
	rm -f ids_engine ids_engine.exe ecu_simulator ecu_simulator.exe attack_simulator attack_simulator.exe
