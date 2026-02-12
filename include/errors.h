#ifndef ERRORS_H
#define ERRORS_H

#include <stdio.h>

// All the error codes related to file operations
typedef enum {
    ERR_NONE = 0,
    ERR_OPEN_FAILED,
    ERR_INVALID_FILE_SIZE,
    ERR_MEMORY_ALLOCATION_FAILED,
    ERR_ALLOC_FAILED,
    ERR_READ_FAILED,
    ERR_INVALID_SIZE
} FileError;

// Logging levels
typedef enum {
    FATAL = 0,
    ERROR,
    WARN,
    INFO,
    DEBUG
} LogType;

// Function declarations
char* read_file(char* fileName);
void file_log(LogType type, char* message, ...);

// Helper macro for fopen with error checking
#define Fopen(filename, mode) fopen(filename, mode)

#endif 