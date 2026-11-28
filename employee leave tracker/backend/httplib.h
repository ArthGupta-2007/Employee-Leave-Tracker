#ifndef HTTPLIB_H
#define HTTPLIB_H

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#pragma comment(lib, "ws2_32.lib")
typedef int socklen_t;
#else
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#define SOCKET int
#define INVALID_SOCKET (-1)
#define SOCKET_ERROR (-1)
#define closesocket close
#endif

#include <string>
#include <vector>
#include <map>
#include <functional>
#include <sstream>
#include <iostream>
#include <fstream>
#include <algorithm>
#include <cctype>
#include <cstring>

namespace httplib {

struct Request {
    std::string method;
    std::string path;
    std::string body;
    std::map<std::string, std::string> headers;
    std::map<std::string, std::string> params;

    std::string get_header_value(const std::string& key) const {
        std::string lower_key = key;
        std::transform(lower_key.begin(), lower_key.end(), lower_key.begin(), ::tolower);
        for (auto const& h : headers) {
            std::string hk = h.first;
            std::transform(hk.begin(), hk.end(), hk.begin(), ::tolower);
            if (hk == lower_key) return h.second;
        }
        return "";
    }

    bool has_header(const std::string& key) const {
        return !get_header_value(key).empty();
    }
};

struct Response {
    int status;
    std::map<std::string, std::string> headers;
    std::string body;

    Response() : status(200) {
        headers["Access-Control-Allow-Origin"] = "*";
        headers["Access-Control-Allow-Methods"] = "GET, POST, PUT, DELETE, OPTIONS";
        headers["Access-Control-Allow-Headers"] = "Content-Type, Authorization, X-Requested-With";
        headers["Connection"] = "close";
    }

    void set_content(const std::string& s, const char* content_type) {
        body = s;
        headers["Content-Type"] = content_type;
        headers["Content-Length"] = std::to_string(body.size());
    }

    void set_header(const std::string& key, const std::string& val) {
        headers[key] = val;
    }
};

class Server {
public:
    using Handler = std::function<void(const Request&, Response&)>;

private:
    struct Route {
        std::string method;
        std::string pattern;
        Handler handler;
    };

    std::vector<Route> routes_;
    std::map<std::string, std::string> mount_points_;
    SOCKET server_socket_;
    bool is_running_;

public:
    Server() : server_socket_(INVALID_SOCKET), is_running_(false) {
#ifdef _WIN32
        WSADATA wsa;
        WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
    }

    ~Server() {
        stop();
#ifdef _WIN32
        WSACleanup();
#endif
    }

    Server& Get(const std::string& pattern, Handler handler) {
        routes_.push_back({"GET", pattern, handler});
        return *this;
    }

    Server& Post(const std::string& pattern, Handler handler) {
        routes_.push_back({"POST", pattern, handler});
        return *this;
    }

    Server& Put(const std::string& pattern, Handler handler) {
        routes_.push_back({"PUT", pattern, handler});
        return *this;
    }

    Server& Delete(const std::string& pattern, Handler handler) {
        routes_.push_back({"DELETE", pattern, handler});
        return *this;
    }

    Server& Options(const std::string& pattern, Handler handler) {
        routes_.push_back({"OPTIONS", pattern, handler});
        return *this;
    }

    bool set_mount_point(const std::string& mount_point, const std::string& dir) {
        mount_points_[mount_point] = dir;
        return true;
    }

    bool listen(const char* host, int port) {
        server_socket_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (server_socket_ == INVALID_SOCKET) {
            std::cerr << "Failed to create socket\n";
            return false;
        }

        int opt = 1;
        setsockopt(server_socket_, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));

        sockaddr_in server_addr;
        memset(&server_addr, 0, sizeof(server_addr));
        server_addr.sin_family = AF_INET;
        server_addr.sin_port = htons(port);
        server_addr.sin_addr.s_addr = (host && std::string(host) != "0.0.0.0") ? inet_addr(host) : INADDR_ANY;

        if (bind(server_socket_, (sockaddr*)&server_addr, sizeof(server_addr)) == SOCKET_ERROR) {
#ifdef _WIN32
            std::cerr << "Bind failed on port " << port << " (WSA Error: " << WSAGetLastError() << ")\n";
#else
            std::cerr << "Bind failed on port " << port << "\n";
#endif
            closesocket(server_socket_);
            return false;
        }

        if (::listen(server_socket_, SOMAXCONN) == SOCKET_ERROR) {
            std::cerr << "Listen failed\n";
            closesocket(server_socket_);
            return false;
        }

        is_running_ = true;
        std::cout << "========================================================\n";
        std::cout << " Employee Leave Tracker Server active on http://localhost:" << port << "\n";
        std::cout << " REST API Active at http://localhost:" << port << "/api\n";
        std::cout << " Plain text database storage active in data/\n";
        std::cout << "========================================================\n";

        while (is_running_) {
            sockaddr_in client_addr;
            socklen_t client_len = sizeof(client_addr);
            SOCKET client_socket = accept(server_socket_, (sockaddr*)&client_addr, &client_len);

            if (client_socket == INVALID_SOCKET) {
                if (!is_running_) break;
                continue;
            }

            handle_client(client_socket);
        }

        return true;
    }

    void stop() {
        if (is_running_) {
            is_running_ = false;
            if (server_socket_ != INVALID_SOCKET) {
                closesocket(server_socket_);
                server_socket_ = INVALID_SOCKET;
            }
        }
    }

private:
    std::string get_mime_type(const std::string& path) {
        if (path.rfind(".html") != std::string::npos || path.rfind(".htm") != std::string::npos) return "text/html; charset=utf-8";
        if (path.rfind(".css") != std::string::npos) return "text/css; charset=utf-8";
        if (path.rfind(".js") != std::string::npos) return "application/javascript; charset=utf-8";
        if (path.rfind(".json") != std::string::npos) return "application/json; charset=utf-8";
        if (path.rfind(".png") != std::string::npos) return "image/png";
        if (path.rfind(".jpg") != std::string::npos || path.rfind(".jpeg") != std::string::npos) return "image/jpeg";
        if (path.rfind(".svg") != std::string::npos) return "image/svg+xml";
        if (path.rfind(".ico") != std::string::npos) return "image/x-icon";
        if (path.rfind(".pdf") != std::string::npos) return "application/pdf";
        if (path.rfind(".txt") != std::string::npos) return "text/plain; charset=utf-8";
        return "text/plain";
    }

    bool serve_static_file(const std::string& path, Response& res) {
        std::string req_path = path;
        if (req_path == "/") req_path = "/index.html";

        for (auto const& mp : mount_points_) {
            const std::string& prefix = mp.first;
            const std::string& base_dir = mp.second;

            if (prefix == "/" || req_path.find(prefix) == 0) {
                std::string rel_path = (prefix == "/") ? req_path : req_path.substr(prefix.size());
                if (!rel_path.empty() && rel_path[0] == '/') rel_path = rel_path.substr(1);

                std::string file_path = base_dir;
                if (!file_path.empty() && file_path.back() != '/' && file_path.back() != '\\') {
                    file_path += "/";
                }
                file_path += rel_path;

                std::ifstream f(file_path.c_str(), std::ios::binary);
                if (f.is_open()) {
                    std::ostringstream ss;
                    ss << f.rdbuf();
                    res.status = 200;
                    res.set_content(ss.str(), get_mime_type(file_path).c_str());
                    return true;
                }
            }
        }
        return false;
    }

    void handle_client(SOCKET client_socket) {
        char buffer[8192];
        std::string raw_request;
        int bytes_received = recv(client_socket, buffer, sizeof(buffer) - 1, 0);

        if (bytes_received <= 0) {
            closesocket(client_socket);
            return;
        }

        buffer[bytes_received] = '\0';
        raw_request.append(buffer, bytes_received);

        size_t header_end = raw_request.find("\r\n\r\n");
        if (header_end == std::string::npos) {
            closesocket(client_socket);
            return;
        }

        std::string header_part = raw_request.substr(0, header_end);
        std::istringstream stream(header_part);
        std::string line;

        std::getline(stream, line);
        if (!line.empty() && line.back() == '\r') line.pop_back();

        std::istringstream req_line(line);
        Request req;
        std::string full_path;
        req_line >> req.method >> full_path;

        size_t qpos = full_path.find('?');
        if (qpos != std::string::npos) {
            req.path = full_path.substr(0, qpos);
            std::string query = full_path.substr(qpos + 1);
            std::istringstream qss(query);
            std::string pair;
            while (std::getline(qss, pair, '&')) {
                size_t eq = pair.find('=');
                if (eq != std::string::npos) {
                    req.params[pair.substr(0, eq)] = pair.substr(eq + 1);
                } else {
                    req.params[pair] = "";
                }
            }
        } else {
            req.path = full_path;
        }

        size_t content_length = 0;
        while (std::getline(stream, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty()) break;
            size_t colon = line.find(':');
            if (colon != std::string::npos) {
                std::string k = line.substr(0, colon);
                std::string v = line.substr(colon + 1);
                while (!v.empty() && v.front() == ' ') v.erase(v.begin());
                req.headers[k] = v;
                std::string lk = k;
                std::transform(lk.begin(), lk.end(), lk.begin(), ::tolower);
                if (lk == "content-length") {
                    content_length = std::stoul(v);
                }
            }
        }

        req.body = raw_request.substr(header_end + 4);
        while (req.body.size() < content_length) {
            bytes_received = recv(client_socket, buffer, sizeof(buffer) - 1, 0);
            if (bytes_received <= 0) break;
            buffer[bytes_received] = '\0';
            req.body.append(buffer, bytes_received);
        }

        Response res;

        if (req.method == "OPTIONS") {
            res.status = 200;
            res.set_content("", "text/plain");
        } else {
            bool matched = false;
            for (auto const& r : routes_) {
                if (r.method == req.method && (r.pattern == req.path || (r.pattern == "*" && req.path.find("/api/") == 0))) {
                    r.handler(req, res);
                    matched = true;
                    break;
                }
            }

            if (!matched) {
                if (req.method == "GET" && serve_static_file(req.path, res)) {
                    matched = true;
                } else {
                    res.status = 404;
                    res.set_content("{\"error\":\"Endpoint not found\",\"path\":\"" + req.path + "\"}", "application/json");
                }
            }
        }

        std::ostringstream response_stream;
        response_stream << "HTTP/1.1 " << res.status << " ";
        switch (res.status) {
            case 200: response_stream << "OK"; break;
            case 201: response_stream << "Created"; break;
            case 204: response_stream << "No Content"; break;
            case 400: response_stream << "Bad Request"; break;
            case 401: response_stream << "Unauthorized"; break;
            case 403: response_stream << "Forbidden"; break;
            case 404: response_stream << "Not Found"; break;
            case 409: response_stream << "Conflict"; break;
            case 500: response_stream << "Internal Server Error"; break;
            default: response_stream << "OK"; break;
        }
        response_stream << "\r\n";

        for (auto const& h : res.headers) {
            response_stream << h.first << ": " << h.second << "\r\n";
        }
        response_stream << "\r\n";
        response_stream << res.body;

        std::string resp_str = response_stream.str();
        send(client_socket, resp_str.c_str(), static_cast<int>(resp_str.size()), 0);

#ifdef _WIN32
        shutdown(client_socket, SD_BOTH);
#else
        shutdown(client_socket, SHUT_RDWR);
#endif
        closesocket(client_socket);
    }
};

} // namespace httplib

#endif // HTTPLIB_H
