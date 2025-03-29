#pragma once

#include "rpc_wrapper/interface.h"

using rpc_wrapper::io::RxPacket;
using rpc_wrapper::io::TxPacket;
using IoConfig = rpc_wrapper::io::_::Config;

constexpr int VarLogChannel = 1;

/// @brief The RegisterAs() function, except we can call it locally
int local_register_as(tid_t, std::string&, int channel);
void read_lua_config(const char* code, const char* name);
void add_io_config(tid_t, IoConfig);
void init_varlog();
void putc_varlog(char c);

void Defer_WhoIs(TaskName name);
void Defer_Read_VarLog(uint64_t offset);
void Write_VarLog(TxPacket);
