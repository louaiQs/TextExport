CC ?= gcc
AR ?= ar
PYTHON ?= python

STD = -std=c99
WARN = -Wall -Wextra -Wpedantic
CFLAGS ?= -O2
CPPFLAGS ?=
LDLIBS ?= -lm

ifeq ($(OS),Windows_NT)
SHELL := /bin/sh
EXE := .exe
THREAD_FLAGS := -pthread
else
EXE :=
THREAD_FLAGS := -pthread
endif

BUILD_DIR := build
TEST_OUT := $(BUILD_DIR)/test_output
LIB := $(BUILD_DIR)/libtextexport.a
HEADERS := textexport.h third_party/stb_image_write.h

all: $(LIB) $(BUILD_DIR)/export_demo$(EXE)

lib: $(LIB)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/textexport.o: textexport.c $(HEADERS) | $(BUILD_DIR)
	$(CC) $(STD) $(CPPFLAGS) $(CFLAGS) $(WARN) -I. -c textexport.c -o $@

$(LIB): $(BUILD_DIR)/textexport.o
	$(AR) rcs $@ $^

$(BUILD_DIR)/export_demo$(EXE): examples/export_demo.c $(LIB) $(HEADERS) | $(BUILD_DIR)
	$(CC) $(STD) $(CPPFLAGS) $(CFLAGS) $(WARN) -I. examples/export_demo.c $(LIB) $(LDLIBS) -o $@

example: $(BUILD_DIR)/export_demo$(EXE)

$(BUILD_DIR)/textexport_test.o: textexport.c $(HEADERS) | $(BUILD_DIR)
	$(CC) $(STD) $(CPPFLAGS) $(CFLAGS) $(WARN) -DTE_TEST_HOOKS -I. -c textexport.c -o $@

$(BUILD_DIR)/test_textexport$(EXE): tests/test_textexport.c $(BUILD_DIR)/textexport_test.o $(HEADERS) | $(BUILD_DIR)
	$(CC) $(STD) $(CPPFLAGS) $(CFLAGS) $(WARN) -DTE_TEST_HOOKS -I. tests/test_textexport.c $(BUILD_DIR)/textexport_test.o $(LDLIBS) -o $@

$(BUILD_DIR)/test_threads$(EXE): tests/test_threads.c $(BUILD_DIR)/textexport.o $(HEADERS) | $(BUILD_DIR)
	$(CC) $(STD) $(CPPFLAGS) $(CFLAGS) $(WARN) $(THREAD_FLAGS) -I. tests/test_threads.c $(BUILD_DIR)/textexport.o $(LDLIBS) -o $@

test: $(BUILD_DIR)/test_textexport$(EXE) $(BUILD_DIR)/test_threads$(EXE)
	rm -rf $(TEST_OUT)
	mkdir -p $(TEST_OUT)
	$(BUILD_DIR)/test_textexport$(EXE) $(TEST_OUT)
	$(BUILD_DIR)/test_threads$(EXE) $(TEST_OUT)
	$(PYTHON) tests/validate_outputs.py $(TEST_OUT)

clean:
	rm -rf $(BUILD_DIR)

.PHONY: all lib example test clean
