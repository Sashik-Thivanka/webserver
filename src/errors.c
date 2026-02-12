#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>
#include <time.h>
#include <string.h>
#include "../include/errors.h"

char* read_file(char* fileName) {
    FileError err = ERR_NONE;
    char *buffer = NULL;
    FILE *fp = NULL;

    fp = Fopen(fileName, "rb");
    if (!fp) {
        file_log(ERROR, "Failed to read the file: %s", fileName);
        err = ERR_OPEN_FAILED;
        goto handle_errors;
    }

    fseek(fp, 0, SEEK_END);
    long size = ftell(fp);
    if (size <= 0) {
        file_log(ERROR, "Invalid file size: %s", fileName);
        err = ERR_INVALID_FILE_SIZE;
        goto handle_errors;
    }
    
    rewind(fp);
    
    // Allocate buffer with space for null terminator
    buffer = (char *)malloc(size + 1);
    if (!buffer) {
        file_log(ERROR, "Failed to allocate memory for file: %s", fileName);
        err = ERR_MEMORY_ALLOCATION_FAILED;
        goto handle_errors;
    }

    size_t readSize = fread(buffer, 1, size, fp);
    if (readSize != (size_t)size) {
        file_log(ERROR, "File reading interrupted: %s", fileName);
        err = ERR_READ_FAILED;
        goto handle_errors;
    }

    // Add string terminator to end of buffer
    buffer[size] = '\0';

handle_errors:
    switch(err) {
        case ERR_READ_FAILED:
            free(buffer);
            buffer = NULL;
            // Fall through
        case ERR_MEMORY_ALLOCATION_FAILED:
        case ERR_ALLOC_FAILED:
        case ERR_INVALID_FILE_SIZE:
        case ERR_INVALID_SIZE: 
            if (fp) fclose(fp);
            break;
        case ERR_OPEN_FAILED:
        case ERR_NONE:
        default: 
            if (fp) fclose(fp);
            break;
    }
    
    return buffer;
}

void file_log(LogType type, char* message, ...) {
    va_list args;
    time_t now;
    char timeBuffer[100];
    struct tm *timeInfo;

    FILE *fp = fopen("logs/server.log", "a");
    if (!fp) {
        perror("file_log ERROR: File open failed");
        fp = stdout;
    }

    time(&now);
    timeInfo = localtime(&now);
    if (!timeInfo) {
        perror("file_log ERROR: Cannot extract timezone information");
        if (fp != stdout) fclose(fp);
        return;
    }

    if (!strftime(timeBuffer, sizeof(timeBuffer), "%Y-%m-%d %H:%M:%S", timeInfo)) {
        perror("file_log ERROR: formatted time output not written");
        if (fp != stdout) fclose(fp);
        return;
    }

    // Write to log file (without colors)
    fprintf(fp, "[%s] ", timeBuffer);

    // Write to console (with colors)
    printf("\e[0;37m[%s]\e[0m ", timeBuffer);

    char *statusBuffer;
    char *plainStatusBuffer;
    switch (type) {
        case FATAL: 
            statusBuffer = "\e[0;31m[FATAL]\e[0m"; 
            plainStatusBuffer = "[FATAL]";
            break;
        case ERROR: 
            statusBuffer = "\e[0;31m[ERROR]\e[0m"; 
            plainStatusBuffer = "[ERROR]";
            break;
        case WARN:  
            statusBuffer = "\e[0;33m[WARN]\e[0m";  
            plainStatusBuffer = "[WARN]";
            break;
        case INFO:  
            statusBuffer = "\e[0;32m[INFO]\e[0m";  
            plainStatusBuffer = "[INFO]";
            break;
        case DEBUG: 
            statusBuffer = "\e[0;34m[DEBUG]\e[0m"; 
            plainStatusBuffer = "[DEBUG]";
            break;
        default:    
            statusBuffer = "[UNKNOWN]";            
            plainStatusBuffer = "[UNKNOWN]";
            break;
    }

    // Write to log file (plain text)
    fprintf(fp, "%s ", plainStatusBuffer);
    
    // Write to console (colored)
    printf("%s ", statusBuffer);

    // Write message to both file and console
    va_start(args, message);
    vfprintf(fp, message, args);
    va_end(args);
    
    va_start(args, message);
    vprintf(message, args);
    va_end(args);

    fprintf(fp, "\n");
    printf("\n");

    if (fp != stdout) fclose(fp);
}