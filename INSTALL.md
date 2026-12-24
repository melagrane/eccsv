# Installing eccsv

## Requirements

- Git
- CMake
- A C compiler

## Steps

1. Get the source:

   ```sh
   git clone https://github.com/melagrane/eccsv.git external/eccsv
   ```
   or
    ```sh
   git submodule add https://github.com/melagrane/eccsv.git external/eccsv
    ```

2. Add the subdirectory in your `CMakeLists.txt`:

   ```cmake
   cmake_minimum_required(VERSION 3.15)
   project(foo C)

   add_subdirectory(external/eccsv)

   add_executable(foo foo.c)
   target_link_libraries(foo PRIVATE eccsv)
   ```

3. Include the header in your code:

   ```c
   #include <eccsv.h>
   ```

4. Configure and build:

   ```sh
   cmake -S . -B build
   cmake --build build
   ```