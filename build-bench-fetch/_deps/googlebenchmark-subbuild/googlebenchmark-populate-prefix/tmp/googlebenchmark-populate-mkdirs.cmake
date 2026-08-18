# Distributed under the OSI-approved BSD 3-Clause License.  See accompanying
# file LICENSE.rst or https://cmake.org/licensing for details.

cmake_minimum_required(VERSION ${CMAKE_VERSION}) # this file comes with cmake

# If CMAKE_DISABLE_SOURCE_CHANGES is set to true and the source directory is an
# existing directory in our source tree, calling file(MAKE_DIRECTORY) on it
# would cause a fatal error, even though it would be a no-op.
if(NOT EXISTS "/Users/alexander/Documents/документы/Яндекс/Lock-Free MPMC Job System/build-bench-fetch/_deps/googlebenchmark-src")
  file(MAKE_DIRECTORY "/Users/alexander/Documents/документы/Яндекс/Lock-Free MPMC Job System/build-bench-fetch/_deps/googlebenchmark-src")
endif()
file(MAKE_DIRECTORY
  "/Users/alexander/Documents/документы/Яндекс/Lock-Free MPMC Job System/build-bench-fetch/_deps/googlebenchmark-build"
  "/Users/alexander/Documents/документы/Яндекс/Lock-Free MPMC Job System/build-bench-fetch/_deps/googlebenchmark-subbuild/googlebenchmark-populate-prefix"
  "/Users/alexander/Documents/документы/Яндекс/Lock-Free MPMC Job System/build-bench-fetch/_deps/googlebenchmark-subbuild/googlebenchmark-populate-prefix/tmp"
  "/Users/alexander/Documents/документы/Яндекс/Lock-Free MPMC Job System/build-bench-fetch/_deps/googlebenchmark-subbuild/googlebenchmark-populate-prefix/src/googlebenchmark-populate-stamp"
  "/Users/alexander/Documents/документы/Яндекс/Lock-Free MPMC Job System/build-bench-fetch/_deps/googlebenchmark-subbuild/googlebenchmark-populate-prefix/src"
  "/Users/alexander/Documents/документы/Яндекс/Lock-Free MPMC Job System/build-bench-fetch/_deps/googlebenchmark-subbuild/googlebenchmark-populate-prefix/src/googlebenchmark-populate-stamp"
)

set(configSubDirs )
foreach(subDir IN LISTS configSubDirs)
    file(MAKE_DIRECTORY "/Users/alexander/Documents/документы/Яндекс/Lock-Free MPMC Job System/build-bench-fetch/_deps/googlebenchmark-subbuild/googlebenchmark-populate-prefix/src/googlebenchmark-populate-stamp/${subDir}")
endforeach()
if(cfgdir)
  file(MAKE_DIRECTORY "/Users/alexander/Documents/документы/Яндекс/Lock-Free MPMC Job System/build-bench-fetch/_deps/googlebenchmark-subbuild/googlebenchmark-populate-prefix/src/googlebenchmark-populate-stamp${cfgdir}") # cfgdir has leading slash
endif()
