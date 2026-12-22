cmake_minimum_required(VERSION 3.16)
set(EXTRA_COMPONENT_DIRS "")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# Solo se compila lo necesario: arranca antes y ocupa menos.
set(COMPONENTS main)
project(gta_retro_p4)
