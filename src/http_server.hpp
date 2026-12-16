#pragma once

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <cstring>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace ecc::http {

struct Request {
    std::string method;
    std::string path;
    std::string query;
    std::map<std::string, std::string> headers; // lowercase keys
    std::string body;
    std::string remoteIp;

    std::string getHeader(const std::string& key) const {
        std::string lower = key;
        std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        auto it = headers.find(lower);
        return it == headers.end() ? "" : it->second;
    }

    std::string getCookie(const std::string& name) const {
        std::string cookieHeader = getHeader("cookie");
        if (cookieHeader.empty()) return "";
        std::istringstream ss(cookieHeader);
        std::string pair;
        while (std::getline(ss, pair, ';')) {
            size_t eq = pair.find('=');
            if (eq == std::string::npos) continue;
            std::string k = pair.substr(0, eq);
            std::string v = pair.substr(eq + 1);
            size_t ks = k.find_first_not_of(" \t");
            size_t ke = k.find_last_not_of(" \t");
            if (ks == std::string::npos) continue;
            k = k.substr(ks, ke - ks + 1);
            if (k == name) {
                size_t vs = v.find_first_not_of(" \t");
                size_t ve = v.find_last_not_of(" \t");
                return (vs == std::string::npos) ? "" : v.substr(vs, ve - vs + 1);
            }
        }
        return "";
    }

    std::string clientIp() const {
        std::string xff = getHeader("x-forwarded-for");
        if (!xff.empty()) {
            size_t comma = xff.find(',');
            std::string first = (comma == std::string::npos) ? xff : xff.substr(0, comma);
            size_t s = first.find_first_not_of(" \t");
            size_t e = first.find_last_not_of(" \t");
            if (s != std::string::npos) return first.substr(s, e - s + 1);
        }
        return remoteIp;
    }

    bool isHttps() const {
        std::string proto = getHeader("x-forwarded-proto");
        std::transform(proto.begin(), proto.end(), proto.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return proto == "https";
    }
};

struct Response {
    int status = 200;
    std::map<std::string, std::string> headers;
    std::vector<std::string> setCookies;
    std::string body;
    bool streamFile = false;
    std::string filePath;
    uint64_t fileStart = 0;
    uint64_t fileLength = 0;
    uint64_t fileTotalSize = 0;

    void setJson(int code, const std::string& jsonStr) {
        status = code;
        headers["Content-Type"] = "application/json; charset=utf-8";
        headers["Cache-Control"] = "no-store";
        body = jsonStr;
    }
};

using Handler = std::function<void(const Request&, Response&)>;

class Server {
public:
    void Get(const std::string& path, Handler h) { getRoutes_[path] = std::move(h); }
    void Post(const std::string& path, Handler h) { postRoutes_[path] = std::move(h); }
    void setFallback(Handler h) { fallback_ = std::move(h); }

    bool bindAndListen(const std::string& host, int port, int& outBoundPort) {
        listenFd_ = ::socket(AF_INET, SOCK_STREAM, 0);
        if (listenFd_ < 0) return false;

        int opt = 1;
        ::setsockopt(listenFd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(static_cast<uint16_t>(port));
        addr.sin_addr.s_addr = (host == "127.0.0.1") ? htonl(INADDR_LOOPBACK) : INADDR_ANY;

        if (::bind(listenFd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
            ::close(listenFd_);
            listenFd_ = -1;
            return false;
        }
        if (::listen(listenFd_, 128) < 0) {
            ::close(listenFd_);
            listenFd_ = -1;
            return false;
        }

        socklen_t len = sizeof(addr);
        if (::getsockname(listenFd_, reinterpret_cast<sockaddr*>(&addr), &len) == 0) {
            outBoundPort = ntohs(addr.sin_port);
        } else {
            outBoundPort = port;
        }
        running_ = true;
        return true;
    }

    void runLoop() {
        while (running_) {
            sockaddr_in clientAddr{};
            socklen_t clientLen = sizeof(clientAddr);
            int clientFd = ::accept(listenFd_, reinterpret_cast<sockaddr*>(&clientAddr), &clientLen);
            if (clientFd < 0) {
                if (!running_ || errno == EBADF || errno == EINVAL) break;
                continue;
            }
            char ipBuf[INET_ADDRSTRLEN] = {0};
            ::inet_ntop(AF_INET, &clientAddr.sin_addr, ipBuf, sizeof(ipBuf));
            std::string ip(ipBuf);
            std::thread([this, clientFd, ip]() {
                handleClient(clientFd, ip);
            }).detach();
        }
    }

    void stop() {
        running_ = false;
        if (listenFd_ >= 0) {
            ::shutdown(listenFd_, SHUT_RDWR);
            ::close(listenFd_);
            listenFd_ = -1;
        }
    }

    static bool serveFileWithRange(const Request& req, Response& res, const std::string& path, const std::string& contentType, const std::string& contentDisposition = "") {
        struct stat st{};
        if (::stat(path.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) {
            return false;
        }
        uint64_t totalSize = static_cast<uint64_t>(st.st_size);
        res.headers["Content-Type"] = contentType;
        res.headers["Accept-Ranges"] = "bytes";
        if (!contentDisposition.empty()) {
            res.headers["Content-Disposition"] = contentDisposition;
        }

        std::string rangeHdr = req.getHeader("range");
        if (!rangeHdr.empty() && rangeHdr.rfind("bytes=", 0) == 0 && totalSize > 0) {
            std::string spec = rangeHdr.substr(6);
            size_t dash = spec.find('-');
            if (dash != std::string::npos) {
                std::string startStr = spec.substr(0, dash);
                std::string endStr = spec.substr(dash + 1);
                uint64_t start = 0;
                uint64_t end = totalSize - 1;
                try {
                    if (!startStr.empty()) start = std::stoull(startStr);
                    if (!endStr.empty()) end = std::stoull(endStr);
                    if (startStr.empty() && !endStr.empty()) {
                        uint64_t suffix = std::stoull(endStr);
                        start = suffix >= totalSize ? 0 : totalSize - suffix;
                        end = totalSize - 1;
                    }
                    if (start <= end && start < totalSize) {
                        if (end >= totalSize) end = totalSize - 1;
                        res.status = 206;
                        res.headers["Content-Range"] = "bytes " + std::to_string(start) + "-" + std::to_string(end) + "/" + std::to_string(totalSize);
                        res.streamFile = true;
                        res.filePath = path;
                        res.fileStart = start;
                        res.fileLength = (end - start) + 1;
                        res.fileTotalSize = totalSize;
                        return true;
                    }
                } catch (...) {
                    // Fall through to 200 full file
                }
            }
        }

        res.status = 200;
        res.streamFile = true;
        res.filePath = path;
        res.fileStart = 0;
        res.fileLength = totalSize;
        res.fileTotalSize = totalSize;
        return true;
    }

private:
    int listenFd_ = -1;
    std::atomic<bool> running_{false};
    std::map<std::string, Handler> getRoutes_;
    std::map<std::string, Handler> postRoutes_;
    Handler fallback_;

    static std::string statusText(int code) {
        switch (code) {
            case 200: return "OK";
            case 204: return "No Content";
            case 206: return "Partial Content";
            case 400: return "Bad Request";
            case 401: return "Unauthorized";
            case 403: return "Forbidden";
            case 404: return "Not Found";
            case 405: return "Method Not Allowed";
            case 409: return "Conflict";
            case 413: return "Payload Too Large";
            case 429: return "Too Many Requests";
            default: return "Internal Server Error";
        }
    }

    static bool sendAll(int fd, const char* data, size_t len) {
        size_t sent = 0;
        while (sent < len) {
            ssize_t n = ::send(fd, data + sent, len - sent, MSG_NOSIGNAL);
            if (n <= 0) return false;
            sent += static_cast<size_t>(n);
        }
        return true;
    }

    void handleClient(int fd, const std::string& remoteIp) {
        timeval tv{10, 0};
        ::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        ::setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

        std::string raw;
        char buf[8192];
        size_t headerEnd = std::string::npos;
        while (raw.size() < 65536) {
            ssize_t n = ::recv(fd, buf, sizeof(buf), 0);
            if (n <= 0) break;
            raw.append(buf, static_cast<size_t>(n));
            headerEnd = raw.find("\r\n\r\n");
            if (headerEnd != std::string::npos) break;
        }
        if (headerEnd == std::string::npos) {
            ::close(fd);
            return;
        }

        std::string headerPart = raw.substr(0, headerEnd);
        std::string body = raw.substr(headerEnd + 4);

        std::istringstream hs(headerPart);
        std::string reqLine;
        std::getline(hs, reqLine);
        if (!reqLine.empty() && reqLine.back() == '\r') reqLine.pop_back();

        std::istringstream rls(reqLine);
        Request req;
        std::string target, version;
        rls >> req.method >> target >> version;
        req.remoteIp = remoteIp;

        size_t qpos = target.find('?');
        if (qpos != std::string::npos) {
            req.path = target.substr(0, qpos);
            req.query = target.substr(qpos + 1);
        } else {
            req.path = target;
        }

        std::string line;
        while (std::getline(hs, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            size_t col = line.find(':');
            if (col == std::string::npos) continue;
            std::string k = line.substr(0, col);
            std::string v = line.substr(col + 1);
            std::transform(k.begin(), k.end(), k.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            size_t vs = v.find_first_not_of(" \t");
            size_t ve = v.find_last_not_of(" \t");
            req.headers[k] = (vs == std::string::npos) ? "" : v.substr(vs, ve - vs + 1);
        }

        std::string clStr = req.getHeader("content-length");
        if (!clStr.empty()) {
            size_t contentLen = 0;
            try { contentLen = std::stoull(clStr); } catch (...) { contentLen = 0; }
            if (contentLen > 1024 * 1024) {
                Response res;
                res.setJson(413, "{\"ok\":false,\"error\":\"Payload too large\"}");
                writeResponse(fd, res);
                ::close(fd);
                return;
            }
            while (body.size() < contentLen) {
                ssize_t n = ::recv(fd, buf, std::min<size_t>(sizeof(buf), contentLen - body.size()), 0);
                if (n <= 0) break;
                body.append(buf, static_cast<size_t>(n));
            }
            if (body.size() > contentLen) body.resize(contentLen);
        }
        req.body = std::move(body);

        Response res;
        res.headers["X-Content-Type-Options"] = "nosniff";
        res.headers["Referrer-Policy"] = "strict-origin-when-cross-origin";

        if (req.method == "GET" || req.method == "HEAD") {
            auto it = getRoutes_.find(req.path);
            if (it != getRoutes_.end()) {
                it->second(req, res);
            } else if (fallback_) {
                fallback_(req, res);
            } else {
                res.setJson(404, "{\"ok\":false,\"error\":\"Not found\"}");
            }
        } else if (req.method == "POST") {
            auto it = postRoutes_.find(req.path);
            if (it != postRoutes_.end()) {
                it->second(req, res);
            } else {
                res.setJson(404, "{\"ok\":false,\"error\":\"Not found\"}");
            }
        } else {
            res.setJson(405, "{\"ok\":false,\"error\":\"Method not allowed\"}");
        }

        writeResponse(fd, res, req.method == "HEAD");
        ::close(fd);
    }

    void writeResponse(int fd, const Response& res, bool headOnly = false) {
        std::ostringstream out;
        out << "HTTP/1.1 " << res.status << " " << statusText(res.status) << "\r\n";
        out << "Connection: close\r\n";
        uint64_t len = res.streamFile ? res.fileLength : static_cast<uint64_t>(res.body.size());
        out << "Content-Length: " << len << "\r\n";
        for (const auto& [k, v] : res.headers) {
            if (k == "Content-Length" || k == "Connection") continue;
            out << k << ": " << v << "\r\n";
        }
        for (const auto& ck : res.setCookies) {
            out << "Set-Cookie: " << ck << "\r\n";
        }
        out << "\r\n";

        std::string hdr = out.str();
        if (!sendAll(fd, hdr.data(), hdr.size())) return;
        if (headOnly) return;

        if (res.streamFile) {
            std::ifstream ifs(res.filePath, std::ios::binary);
            if (!ifs) return;
            ifs.seekg(static_cast<std::streamoff>(res.fileStart));
            uint64_t remaining = res.fileLength;
            char chunk[65536];
            while (remaining > 0) {
                size_t toRead = static_cast<size_t>(std::min<uint64_t>(remaining, sizeof(chunk)));
                ifs.read(chunk, static_cast<std::streamsize>(toRead));
                std::streamsize got = ifs.gcount();
                if (got <= 0) break;
                if (!sendAll(fd, chunk, static_cast<size_t>(got))) break;
                remaining -= static_cast<uint64_t>(got);
            }
        } else if (!res.body.empty()) {
            sendAll(fd, res.body.data(), res.body.size());
        }
    }
};

} // namespace ecc::http
