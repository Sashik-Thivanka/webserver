#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <sys/stat.h>
#include <fcntl.h>
#include "include/errors.h"  

#define PORT 8080
#define BUFFER_SIZE 1024
#define WEBROOT "./html_pages"

// Function to get MIME type based on file extension
const char* get_mime_type(const char* path) {
    const char* ext = strrchr(path, '.');
    if (!ext) return "text/plain";
    
    if (strcmp(ext, ".html") == 0 || strcmp(ext, ".htm") == 0) return "text/html";
    if (strcmp(ext, ".css") == 0) return "text/css";
    if (strcmp(ext, ".js") == 0) return "application/javascript";
    if (strcmp(ext, ".jpg") == 0 || strcmp(ext, ".jpeg") == 0) return "image/jpeg";
    if (strcmp(ext, ".png") == 0) return "image/png";
    if (strcmp(ext, ".gif") == 0) return "image/gif";
    if (strcmp(ext, ".txt") == 0) return "text/plain";
    if (strcmp(ext, ".svg") == 0) return "image/svg+xml";
    if (strcmp(ext, ".pdf") == 0) return "application/pdf";
    
    return "application/octet-stream";
}

// Function to send HTTP response
void send_response(int client_socket, int status_code, const char* status_text, 
                   const char* mime_type, const char* body, int body_length) {
    char header[BUFFER_SIZE];
    
    // Build HTTP header
    int header_length = snprintf(header, BUFFER_SIZE,
        "HTTP/1.1 %d %s\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %d\r\n"
        "Connection: close\r\n"
        "\r\n",
        status_code, status_text, mime_type, body_length);
    
    // Send header
    send(client_socket, header, header_length, 0);
    
    // Send body
    if (body_length > 0 && body != NULL) {
        send(client_socket, body, body_length, 0);
    }
}

// Function to send error response using error page files
void send_error(int client_socket, int status_code, const char* status_text) {
    char error_page_path[BUFFER_SIZE];
    char *error_content = NULL;
    
    // Try to load custom error page
    snprintf(error_page_path, BUFFER_SIZE, "%s/errors/%d.html", WEBROOT, status_code);
    error_content = read_file(error_page_path);
    
    if (error_content != NULL) {
        // Custom error page found
        int content_length = strlen(error_content);
        send_response(client_socket, status_code, status_text, "text/html", 
                     error_content, content_length);
        file_log(INFO, "Served custom error page: %d %s", status_code, status_text);
        free(error_content);
    } else {
        // Fallback to default error message
        char body[BUFFER_SIZE];
        int body_length = snprintf(body, BUFFER_SIZE,
            "<html><head><title>%d %s</title></head>"
            "<body><h1>%d %s</h1><p>An error occurred.</p></body></html>",
            status_code, status_text, status_code, status_text);
        
        send_response(client_socket, status_code, status_text, "text/html", body, body_length);
        file_log(WARN, "Served default error page: %d %s (custom page not found)", 
                status_code, status_text);
    }
}

// Function to serve a file
void serve_file(int client_socket, const char* filepath) {
    struct stat file_stat;
    
    // Check if file exists
    if (stat(filepath, &file_stat) == -1) {
        send_error(client_socket, 404, "Not Found");
        file_log(ERROR, "404 - File not found: %s", filepath);
        return;
    }
    
    // Check if it's a directory
    if (S_ISDIR(file_stat.st_mode)) {
        // Try to serve index.html from directory
        char index_path[BUFFER_SIZE];
        snprintf(index_path, BUFFER_SIZE, "%s/index.html", filepath);
        
        if (stat(index_path, &file_stat) == 0) {
            serve_file(client_socket, index_path);
            return;
        } else {
            send_error(client_socket, 403, "Forbidden");
            file_log(ERROR, "403 - Directory access denied: %s", filepath);
            return;
        }
    }
    
    // Read file using your read_file function
    char *file_content = read_file((char*)filepath);
    if (file_content == NULL) {
        send_error(client_socket, 500, "Internal Server Error");
        file_log(ERROR, "500 - Error reading file: %s", filepath);
        return;
    }
    
    // Get file size and MIME type
    int file_size = strlen(file_content);
    const char* mime_type = get_mime_type(filepath);
    
    // Send response
    send_response(client_socket, 200, "OK", mime_type, file_content, file_size);
    file_log(INFO, "200 - Served file: %s (%s, %d bytes)", filepath, mime_type, file_size);
    
    free(file_content);
}

// Function to handle client request
void handle_request(int client_socket) {
    char buffer[BUFFER_SIZE];
    int received = recv(client_socket, buffer, BUFFER_SIZE - 1, 0);
    
    if (received < 0) {
        file_log(ERROR, "Error receiving data");
        return;
    }
    
    buffer[received] = '\0';
    
    // Parse HTTP request
    char method[16], path[256], protocol[16];
    sscanf(buffer, "%s %s %s", method, path, protocol);
    
    file_log(INFO, "Request: %s %s %s", method, path, protocol);
    
    // Only handle GET requests
    if (strcmp(method, "GET") != 0) {
        send_error(client_socket, 405, "Method Not Allowed");
        return;
    }
    
    // Build file path
    char filepath[BUFFER_SIZE];
    
    // Default to index.html if path is "/"
    if (strcmp(path, "/") == 0) {
        snprintf(filepath, BUFFER_SIZE, "%s/index.html", WEBROOT);
    } else {
        snprintf(filepath, BUFFER_SIZE, "%s%s", WEBROOT, path);
    }
    
    // Security: prevent directory traversal
    if (strstr(filepath, "..") != NULL) {
        send_error(client_socket, 403, "Forbidden");
        file_log(WARN, "403 - Directory traversal attempt blocked: %s", path);
        return;
    }
    
    // Serve the file
    serve_file(client_socket, filepath);
}

int main() {
    int server_socket, client_socket;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_addr_len = sizeof(client_addr);
    
    file_log(INFO, "Starting Web Server...");
    
    // Create socket
    server_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (server_socket == -1) {
        file_log(FATAL, "Socket creation failed");
        exit(EXIT_FAILURE);
    }
    
    // Set socket options to reuse address
    int opt = 1;
    if (setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1) {
        file_log(FATAL, "Setsockopt failed");
        close(server_socket);
        exit(EXIT_FAILURE);
    }
    
    // Configure server address
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(PORT);
    
    // Bind socket
    if (bind(server_socket, (struct sockaddr*)&server_addr, sizeof(server_addr)) == -1) {
        file_log(FATAL, "Bind failed");
        close(server_socket);
        exit(EXIT_FAILURE);
    }
    
    // Listen for connections
    if (listen(server_socket, 10) == -1) {
        file_log(FATAL, "Listen failed");
        close(server_socket);
        exit(EXIT_FAILURE);
    }
    
    file_log(INFO, "Web Server started on port %d", PORT);
    file_log(INFO, "Serving files from: %s", WEBROOT);
    file_log(INFO, "Access it at: http://localhost:%d", PORT);
    
    // Main server loop
    while (1) {
        // Accept client connection
        client_socket = accept(server_socket, (struct sockaddr*)&client_addr, &client_addr_len);
        
        if (client_socket == -1) {
            file_log(ERROR, "Accept failed");
            continue;
        }
        
        // Handle the request
        handle_request(client_socket);
        
        // Close client connection
        close(client_socket);
    }
    
    // Close server socket (never reached in this simple version)
    close(server_socket);
    
    return 0;
}