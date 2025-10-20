# Memory Allocator

A custom memory allocator implemented in C using `sbrk()`.  
It manages heap memory manually with configurable allocation strategies and block coalescing.

## Overview

This project re-implements basic heap management similar to `malloc()` and `free()` to understand low-level memory control in Unix-like systems.

- Implements `alloc()`, `dealloc()`, `allocopt()`, and `allocinfo()`
- Supports allocation algorithms:
  - **FIRST_FIT**, **BEST_FIT**, **WORST_FIT**
- Uses `sbrk()` to expand the heap in fixed increments (`INCREMENT`)
- Splits and merges (coalesces) free blocks to minimize fragmentation
- Tracks statistics via `allocinfo()`

## Features

- Custom free-list linked structure for memory reuse
- Heap expansion limited by user-defined ceiling (`allocopt(limit)`)
- Manual debugging and visualization using `cgdb`

## Tech Stack

C · POSIX (`sbrk`, pointers, structs) · CMake

## Purpose

Designed to deepen understanding of OS-level memory layout, heap management, and allocator algorithms.

---
