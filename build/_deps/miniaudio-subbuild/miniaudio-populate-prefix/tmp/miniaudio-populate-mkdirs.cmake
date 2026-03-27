# Distributed under the OSI-approved BSD 3-Clause License.  See accompanying
# file LICENSE.rst or https://cmake.org/licensing for details.

cmake_minimum_required(VERSION ${CMAKE_VERSION}) # this file comes with cmake

# If CMAKE_DISABLE_SOURCE_CHANGES is set to true and the source directory is an
# existing directory in our source tree, calling file(MAKE_DIRECTORY) on it
# would cause a fatal error, even though it would be a no-op.
if(NOT EXISTS "/Users/hi.kimexarion.ai/kimhanil/test/pathtracer/build/_deps/miniaudio-src")
  file(MAKE_DIRECTORY "/Users/hi.kimexarion.ai/kimhanil/test/pathtracer/build/_deps/miniaudio-src")
endif()
file(MAKE_DIRECTORY
  "/Users/hi.kimexarion.ai/kimhanil/test/pathtracer/build/_deps/miniaudio-build"
  "/Users/hi.kimexarion.ai/kimhanil/test/pathtracer/build/_deps/miniaudio-subbuild/miniaudio-populate-prefix"
  "/Users/hi.kimexarion.ai/kimhanil/test/pathtracer/build/_deps/miniaudio-subbuild/miniaudio-populate-prefix/tmp"
  "/Users/hi.kimexarion.ai/kimhanil/test/pathtracer/build/_deps/miniaudio-subbuild/miniaudio-populate-prefix/src/miniaudio-populate-stamp"
  "/Users/hi.kimexarion.ai/kimhanil/test/pathtracer/build/_deps/miniaudio-subbuild/miniaudio-populate-prefix/src"
  "/Users/hi.kimexarion.ai/kimhanil/test/pathtracer/build/_deps/miniaudio-subbuild/miniaudio-populate-prefix/src/miniaudio-populate-stamp"
)

set(configSubDirs )
foreach(subDir IN LISTS configSubDirs)
    file(MAKE_DIRECTORY "/Users/hi.kimexarion.ai/kimhanil/test/pathtracer/build/_deps/miniaudio-subbuild/miniaudio-populate-prefix/src/miniaudio-populate-stamp/${subDir}")
endforeach()
if(cfgdir)
  file(MAKE_DIRECTORY "/Users/hi.kimexarion.ai/kimhanil/test/pathtracer/build/_deps/miniaudio-subbuild/miniaudio-populate-prefix/src/miniaudio-populate-stamp${cfgdir}") # cfgdir has leading slash
endif()
