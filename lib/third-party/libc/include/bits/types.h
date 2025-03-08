#pragma once

#if !defined(__FILE_defined)
#define __FILE_defined

// Forward-declare the backing type _IO_FILE, declared elsewhere
struct _IO_FILE;

// Opaque type FILE
typedef struct _IO_FILE FILE;

#endif
