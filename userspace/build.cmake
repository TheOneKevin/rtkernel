# FIXME(kevin): This is a hack to get K1 to build, in the future we want to create
# an init ramdisk and put all the programs there instead

set(SOURCES "")
file(GLOB SOURCES
   "${CMAKE_CURRENT_LIST_DIR}/k1/*.cc"
)
target_sources(rtloader PRIVATE ${SOURCES})
