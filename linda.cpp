#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <condition_variable>
#include <cstring>
#include <iostream>
#include <map>
#include <mutex>
#include <queue>
#include <sstream>
#include <string>
#include <thread>

class TupleSpace
{
private:
    std::map<std::string, std::queue<std::string>> space;
    std::mutex mtx;
    std::condition_variable cv;

public:
    void WR(const std::string &k, const std::string &v)
    {
        std::unique_lock<std::mutex> lock(mtx);
        space[k].push(v);
        cv.notify_all();
    }

    std::string RD(const std::string &k)
    {
        std::unique_lock<std::mutex> lock(mtx);
        cv.wait(lock, [&]
                { return space.count(k) && !space[k].empty(); });
        return space[k].front();
    }

    std::string IN(const std::string &k)
    {
        std::unique_lock<std::mutex> lock(mtx);
        cv.wait(lock, [&]
                { return space.count(k) && !space[k].empty(); });

        std::string v = space[k].front();
        space[k].pop();
        if (space[k].empty())
        {
            space.erase(k);
        }
        return v;
    }

    bool EX(const std::string &kin,
            const std::string &kout,
            int svc_id)
    {
        std::unique_lock<std::mutex> lock(mtx);
        cv.wait(lock, [&]
                { return space.count(kin) && !space[kin].empty(); });

        std::string v = space[kin].front();
        space[kin].pop();
        if (space[kin].empty())
        {
            space.erase(kin);
        }

        std::string vout;
        if (!service(svc_id, v, vout))
        {
            return false;
        }

        space[kout].push(vout);
        cv.notify_all();
        return true;
    }

private:
    bool service(int id, const std::string &in, std::string &out)
    {
        switch (id)
        {
        case 1: // uppercase
            out = in;
            for (char &c : out)
                c = std::toupper(c);
            return true;

        case 2: // reverse
            out = std::string(in.rbegin(), in.rend());
            return true;

        case 3: // length
            out = std::to_string(in.size());
            return true;

        default:
            return false;
        }
    }
};

TupleSpace ts;

void handle_client(int sock)
{
    char buffer[1024];

    while (true)
    {
        ssize_t n = recv(sock, buffer, sizeof(buffer) - 1, 0);
        if (n <= 0)
            break;

        buffer[n] = '\0';
        std::string line(buffer);
        if (!line.empty() && line.back() == '\n')
        {
            line.pop_back();
        }

        std::istringstream iss(line);
        std::string cmd;
        iss >> cmd;

        std::string response;

        if (cmd == "WR")
        {
            std::string k, v;
            iss >> k >> v;
            ts.WR(k, v);
            response = "OK";
        }
        else if (cmd == "RD")
        {
            std::string k;
            iss >> k;
            std::string v = ts.RD(k);
            response = "OK " + v;
        }
        else if (cmd == "IN")
        {
            std::string k;
            iss >> k;
            std::string v = ts.IN(k);
            response = "OK " + v;
        }
        else if (cmd == "EX")
        {
            std::string kin, kout;
            int svc;
            iss >> kin >> kout >> svc;
            if (ts.EX(kin, kout, svc))
            {
                response = "OK";
            }
            else
            {
                response = "NO-SERVICE";
            }
        }
        else
        {
            response = "ERROR";
        }

        response.push_back('\n');
        send(sock, response.c_str(), response.size(), 0);
    }

    close(sock);
}

int main(int argc, char *argv[])
{
    int port = 54321;
    if (argc > 1)
    {
        port = std::stoi(argv[1]);
    }

    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0)
    {
        perror("socket");
        return 1;
    }

    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(port);

    if (bind(server_fd, (sockaddr *)&addr, sizeof(addr)) < 0)
    {
        perror("bind");
        return 1;
    }

    if (listen(server_fd, 10) < 0)
    {
        perror("listen");
        return 1;
    }

    std::cout << "Linda C++ listening on port " << port << std::endl;

    while (true)
    {
        int client = accept(server_fd, nullptr, nullptr);
        if (client >= 0)
        {
            std::thread(handle_client, client).detach();
        }
    }
}
