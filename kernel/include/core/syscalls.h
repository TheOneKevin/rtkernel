#pragma once

namespace core::syscalls {

int Create(int priority, void (*function)());
int MyTid();
int MyParentTid();
void Yield();
void Exit();

}
