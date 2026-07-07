# BreezyBox demo for Metalio Claw4 (ESP32-P4 + ESP32-C5)
cmake_minimum_required(VERSION 3.16)

# Only the BreezyBox components we need (not the whole src/components tree).
# Local components/breezybox overrides upstream with Gitee-only eget.
set(EXTRA_COMPONENT_DIRS
    "components/breezybox"
    "../../src/components/breezy_term"
    "components"
)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(breezy_metalio_claw4)
