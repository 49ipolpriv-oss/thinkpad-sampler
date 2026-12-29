CC      := gcc
CFLAGS  := -std=c11 -O2 -Wall -Wextra -D_POSIX_C_SOURCE=200809L $(shell sdl2-config --cflags)
LDFLAGS := $(shell sdl2-config --libs) -lasound -lpthread -lm

SRCS    := src/main.c src/audio.c src/dsp_sp1200.c
TARGET  := sl510-sampler

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(SRCS) src/sampler.h
	$(CC) $(CFLAGS) $(SRCS) -o $(TARGET) $(LDFLAGS)

clean:
	rm -f $(TARGET)
