# Add all sources and then update the target sources
set(SOURCES "")
file(GLOB SOURCES "${CMAKE_CURRENT_LIST_DIR}/*.cc")
target_sources(rtloader PRIVATE ${SOURCES})
