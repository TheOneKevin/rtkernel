add_user_program(
   sbin/iod
   FILES
   "${CMAKE_CURRENT_LIST_DIR}/main.cc"
   "${CMAKE_CURRENT_LIST_DIR}/notifier.cc"
   "${CMAKE_CURRENT_LIST_DIR}/server.cc"
   SYSTEM_COMPONENT
)
if(ENABLE_QEMU)
   target_compile_definitions(sbin_iod PRIVATE ENABLE_QEMU)
endif()
if(ENABLE_UART3_CTS)
   target_compile_definitions(sbin_iod PRIVATE ENABLE_UART3_CTS)
endif()
