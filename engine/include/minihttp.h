// ╔══════════════════════════════════════════════════════════════════════════╗
// ║  Mini Search Engine — Lightweight HTTP Server                           ║
// ║  A minimal HTTP/1.1 server using only Winsock (no external deps).       ║
// ╚══════════════════════════════════════════════════════════════════════════╝

#pragma once

#ifndef MINI_HTTP_H
#define MINI_HTTP_H

#include <winsock2.h>
#include <ws2tcpip.h>

#include <string>
#include <map>
#include <functional>
#include <sstream>
#include <fstream>
#include <iostream>
#include <algorithm>
#include <vector>

namespace minihttp {

// ── Request ────────────────────────────────────────────────────────────────────
struct Request {
    std::string method;
    std::string path;
    std::string queryString;
    std::map<std::string, std::string> params;
    std::map<std::string, std::string> headers;

    std::string getParam(const std::string& key) const {
        auto it = params.find(key);
        return (it != params.end()) ? it->second : "";
    }
};

// ── Response ───────────────────────────────────────────────────────────────────
struct Response {
    int status = 200;
    std::string contentType = "text/plain";
    std::string body;
    std::map<std::string, std::string> headers;

    void setContent(const std::string& content, const std::string& type) {
        body = content;
        contentType = type;
    }

    void setHeader(const std::string& key, const std::string& val) {
        headers[key] = val;
    }

    std::string build() const {
        std::string statusText;
        switch (status) {
            case 200: statusText = "OK"; break;
            case 404: statusText = "Not Found"; break;
            case 400: statusText = "Bad Request"; break;
            case 500: statusText = "Internal Server Error"; break;
            default:  statusText = "OK"; break;
        }

        std::ostringstream oss;
        oss << "HTTP/1.1 " << status << " " << statusText << "\r\n";
        oss << "Content-Type: " << contentType << "\r\n";
        oss << "Content-Length: " << body.size() << "\r\n";
        oss << "Connection: close\r\n";
        for (const auto& h : headers) {
            oss << h.first << ": " << h.second << "\r\n";
        }
        oss << "\r\n";
        oss << body;
        return oss.str();
    }
};

// ── URL Decode ─────────────────────────────────────────────────────────────────
inline std::string urlDecode(const std::string& str) {
    std::string result;
    for (size_t i = 0; i < str.size(); ++i) {
        if (str[i] == '%' && i + 2 < str.size()) {
            int val = 0;
            std::istringstream iss(str.substr(i + 1, 2));
            iss >> std::hex >> val;
            result.push_back(static_cast<char>(val));
            i += 2;
        } else if (str[i] == '+') {
            result.push_back(' ');
        } else {
            result.push_back(str[i]);
        }
    }
    return result;
}

// ── Parse Query String ─────────────────────────────────────────────────────────
inline std::map<std::string, std::string> parseQueryString(const std::string& qs) {
    std::map<std::string, std::string> params;
    std::istringstream stream(qs);
    std::string pair;
    while (std::getline(stream, pair, '&')) {
        size_t eq = pair.find('=');
        if (eq != std::string::npos) {
            params[urlDecode(pair.substr(0, eq))] = urlDecode(pair.substr(eq + 1));
        }
    }
    return params;
}

// ── MIME Type Lookup ───────────────────────────────────────────────────────────
inline std::string getMimeType(const std::string& path) {
    size_t dot = path.rfind('.');
    if (dot == std::string::npos) return "application/octet-stream";
    std::string ext = path.substr(dot);
    if (ext == ".html" || ext == ".htm") return "text/html";
    if (ext == ".css")  return "text/css";
    if (ext == ".js")   return "application/javascript";
    if (ext == ".json") return "application/json";
    if (ext == ".png")  return "image/png";
    if (ext == ".jpg" || ext == ".jpeg") return "image/jpeg";
    if (ext == ".svg")  return "image/svg+xml";
    if (ext == ".ico")  return "image/x-icon";
    if (ext == ".woff2") return "font/woff2";
    if (ext == ".woff")  return "font/woff";
    return "application/octet-stream";
}

// ── Server ─────────────────────────────────────────────────────────────────────
using Handler = std::function<void(const Request&, Response&)>;

class Server {
public:
    Server() {}

    void Get(const std::string& path, Handler handler) {
        routes_[path] = handler;
    }

    void setStaticDir(const std::string& dir) {
        staticDir_ = dir;
    }

    bool listen(const std::string& host, int port) {
        // Initialize Winsock
        WSADATA wsaData;
        if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
            std::cerr << "[Server] WSAStartup failed\n";
            return false;
        }

        // Create socket
        SOCKET listenSock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (listenSock == INVALID_SOCKET) {
            std::cerr << "[Server] socket() failed: " << WSAGetLastError() << "\n";
            WSACleanup();
            return false;
        }

        // Allow address reuse
        int opt = 1;
        setsockopt(listenSock, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));

        // Bind
        struct sockaddr_in serverAddr;
        memset(&serverAddr, 0, sizeof(serverAddr));
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_port = htons(static_cast<u_short>(port));
        serverAddr.sin_addr.s_addr = INADDR_ANY;

        if (bind(listenSock, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
            std::cerr << "[Server] bind() failed: " << WSAGetLastError() << "\n";
            closesocket(listenSock);
            WSACleanup();
            return false;
        }

        // Listen
        if (::listen(listenSock, 10) == SOCKET_ERROR) {
            std::cerr << "[Server] listen() failed: " << WSAGetLastError() << "\n";
            closesocket(listenSock);
            WSACleanup();
            return false;
        }

        std::cout << "[Server] Listening on http://" << host << ":" << port << "\n";

        // Accept loop
        while (true) {
            struct sockaddr_in clientAddr;
            int clientLen = sizeof(clientAddr);
            SOCKET clientSock = accept(listenSock, (struct sockaddr*)&clientAddr, &clientLen);
            if (clientSock == INVALID_SOCKET) continue;

            handleClient(clientSock);
            closesocket(clientSock);
        }

        closesocket(listenSock);
        WSACleanup();
        return true;
    }

private:
    void handleClient(SOCKET sock) {
        // Read request
        std::string requestData;
        char buf[4096];
        int bytesRead = recv(sock, buf, sizeof(buf) - 1, 0);
        if (bytesRead <= 0) return;
        buf[bytesRead] = '\0';
        requestData = buf;

        // Parse request line
        Request req;
        std::istringstream reqStream(requestData);
        std::string requestLine;
        std::getline(reqStream, requestLine);

        // Remove trailing \r
        if (!requestLine.empty() && requestLine.back() == '\r') {
            requestLine.pop_back();
        }

        // Parse method and path
        std::istringstream lineStream(requestLine);
        std::string httpVersion;
        lineStream >> req.method >> req.path >> httpVersion;

        // Parse query string from path
        size_t qpos = req.path.find('?');
        if (qpos != std::string::npos) {
            req.queryString = req.path.substr(qpos + 1);
            req.path = req.path.substr(0, qpos);
            req.params = parseQueryString(req.queryString);
        }

        // Parse headers
        std::string headerLine;
        while (std::getline(reqStream, headerLine)) {
            if (!headerLine.empty() && headerLine.back() == '\r') {
                headerLine.pop_back();
            }
            if (headerLine.empty()) break;
            size_t colon = headerLine.find(':');
            if (colon != std::string::npos) {
                std::string key = headerLine.substr(0, colon);
                std::string val = headerLine.substr(colon + 1);
                // Trim leading space
                if (!val.empty() && val[0] == ' ') val = val.substr(1);
                req.headers[key] = val;
            }
        }

        // Build response
        Response res;
        res.setHeader("Access-Control-Allow-Origin", "*");
        res.setHeader("Access-Control-Allow-Methods", "GET, OPTIONS");

        // Check API routes first
        auto it = routes_.find(req.path);
        if (it != routes_.end()) {
            it->second(req, res);
        } else if (!staticDir_.empty()) {
            // Serve static files
            serveStaticFile(req.path, res);
        } else {
            res.status = 404;
            res.setContent("{\"error\":\"Not found\"}", "application/json");
        }

        // Send response
        std::string responseStr = res.build();
        send(sock, responseStr.c_str(), static_cast<int>(responseStr.size()), 0);
    }

    void serveStaticFile(const std::string& urlPath, Response& res) {
        std::string filePath = staticDir_;

        if (urlPath == "/" || urlPath.empty()) {
            filePath += "/index.html";
        } else {
            filePath += urlPath;
        }

        // Normalize slashes
        for (size_t i = 0; i < filePath.size(); ++i) {
            if (filePath[i] == '/') filePath[i] = '\\';
        }

        // Security: prevent path traversal from user input
        if (urlPath.find("..") != std::string::npos) {
            res.status = 403;
            res.setContent("Forbidden", "text/plain");
            return;
        }

        std::ifstream file(filePath, std::ios::binary);
        if (!file.is_open()) {
            res.status = 404;
            res.setContent("File not found: " + urlPath, "text/plain");
            return;
        }

        std::string content((std::istreambuf_iterator<char>(file)),
                             std::istreambuf_iterator<char>());
        res.setContent(content, getMimeType(filePath));
    }

    std::map<std::string, Handler> routes_;
    std::string staticDir_;
};

} // namespace minihttp

#endif // MINI_HTTP_H
