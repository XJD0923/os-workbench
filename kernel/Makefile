NAME := kernel
SRCS := framework/main.c $(shell find -L ./src/ -name "*.c")
INC_PATH := include/ framework/  
smp ?= 1
export AM_HOME := $(PWD)/../abstract-machine
ifeq ($(ARCH),)
export ARCH := x86-qemu
endif

include $(AM_HOME)/Makefile
NAME   := test