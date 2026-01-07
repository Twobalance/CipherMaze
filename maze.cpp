#include <iostream>
#include <vector>
#include <stack>
#include <queue>
#include <algorithm>
#include <fstream>
#include <sstream>
#include <ctime>
#include <chrono>
#include <random>
#include <openssl/sha.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <functional>
#include <cmath>

using namespace std;
using namespace chrono;

const int MAZE_SIZE = 301;
const int PORT = 8080;

class Maze {
private:
    vector<vector<bool>> grid;
    pair<int, int> start, end;
    vector<pair<int, int>> solution;
    double gen_time = 0.0;
    double solve_time = 0.0;
    string private_key;
    mt19937 rng;

    struct Node {
        int x, y;
        double priority;
        
        Node(int x, int y, double priority) 
            : x(x), y(y), priority(priority) {}
            
        bool operator>(const Node& other) const {
            return priority > other.priority;
        }
    };

    void seed_rng() {
        unsigned char hash[SHA256_DIGEST_LENGTH];
        SHA256(reinterpret_cast<const unsigned char*>(private_key.c_str()), 
              private_key.size(), hash);
        
        seed_seq seq(hash, hash + SHA256_DIGEST_LENGTH);
        rng.seed(seq);
    }

    double heuristic(int x, int y) {
        return abs(x - end.first) + abs(y - end.second);
    }

public:
    Maze(const string& key = "") : grid(MAZE_SIZE, vector<bool>(MAZE_SIZE, false)), private_key(key) {
        seed_rng();
        generate();
    }

    void set_private_key(const string& key) {
        private_key = key;
        seed_rng();
        generate();
    }

    void generate() {
        auto start_time = high_resolution_clock::now();
        
        solution.clear();
        for(auto& row : grid) fill(row.begin(), row.end(), false);
        
        stack<pair<int, int>> st;
        start = {1, 1};
        end = {MAZE_SIZE-2, MAZE_SIZE-2};
        
        st.push(start);
        grid[start.first][start.second] = true;

        vector<pair<int, int>> directions = {{-2,0}, {2,0}, {0,-2}, {0,2}};
        uniform_int_distribution<int> dist(0, 3);

        while (!st.empty()) {
            auto current = st.top();
            st.pop();

            vector<pair<int, int>> neighbors;
            for (auto& dir : directions) {
                pair<int, int> next = {
                    current.first + dir.first,
                    current.second + dir.second
                };
                
                if (next.first > 0 && next.first < MAZE_SIZE-1 && 
                    next.second > 0 && next.second < MAZE_SIZE-1 &&
                    !grid[next.first][next.second]) {
                    neighbors.push_back(next);
                }
            }

            if (!neighbors.empty()) {
                st.push(current);
                shuffle(neighbors.begin(), neighbors.end(), rng);
                auto chosen = neighbors.front();
                grid[(current.first + chosen.first)/2]
                    [(current.second + chosen.second)/2] = true;
                grid[chosen.first][chosen.second] = true;
                st.push(chosen);
            }
        }
        
        auto end_time = high_resolution_clock::now();
        gen_time = duration_cast<microseconds>(end_time - start_time).count() / 1000.0;
    }

    vector<pair<int, int>> solve() {
        auto start_time = high_resolution_clock::now();
        solution.clear();

        priority_queue<Node, vector<Node>, greater<Node>> openSet;
        vector<vector<double>> gScore(MAZE_SIZE, vector<double>(MAZE_SIZE, INFINITY));
        vector<vector<pair<int, int>>> cameFrom(MAZE_SIZE, vector<pair<int, int>>(MAZE_SIZE, {-1,-1}));

        gScore[start.first][start.second] = 0;
        openSet.emplace(start.first, start.second, heuristic(start.first, start.second));

        vector<pair<int, int>> directions = {{-1,0}, {1,0}, {0,-1}, {0,1}};

        while (!openSet.empty()) {
            Node current = openSet.top();
            openSet.pop();

            if (current.x == end.first && current.y == end.second) {
                pair<int, int> node = end;
                while (node != start) {
                    solution.push_back(node);
                    node = cameFrom[node.first][node.second];
                }
                solution.push_back(start);
                reverse(solution.begin(), solution.end());
                break;
            }

            for (auto& dir : directions) {
                int nx = current.x + dir.first;
                int ny = current.y + dir.second;

                if (nx >= 0 && nx < MAZE_SIZE &&
                    ny >= 0 && ny < MAZE_SIZE &&
                    grid[nx][ny]) {
                    
                    double tentative_gScore = gScore[current.x][current.y] + 1;
                    
                    if (tentative_gScore < gScore[nx][ny]) {
                        cameFrom[nx][ny] = {current.x, current.y};
                        gScore[nx][ny] = tentative_gScore;
                        double fScore = tentative_gScore + heuristic(nx, ny);
                        openSet.emplace(nx, ny, fScore);
                    }
                }
            }
        }

        auto end_time = high_resolution_clock::now();
        solve_time = duration_cast<microseconds>(end_time - start_time).count() / 1000.0;
        return solution;
    }

    string toJSON() {
        stringstream json;
        vector<vector<int>> displayGrid(MAZE_SIZE, vector<int>(MAZE_SIZE, 0));
        
        for(int i=0; i<MAZE_SIZE; i++) {
            for(int j=0; j<MAZE_SIZE; j++) {
                displayGrid[i][j] = grid[i][j] ? 1 : 0;
            }
        }
        
        for(auto& p : solution) {
            if(p != start && p != end) {
                displayGrid[p.first][p.second] = 2;
            }
        }

        displayGrid[start.first][start.second] = 3;
        displayGrid[end.first][end.second] = 4;

        json << "{";
        json << "\"maze\":[";
        for(int i=0; i<MAZE_SIZE; i++) {
            json << "[";
            for(int j=0; j<MAZE_SIZE; j++) {
                json << displayGrid[i][j];
                if(j < MAZE_SIZE-1) json << ",";
            }
            json << "]" << (i < MAZE_SIZE-1 ? "," : "");
        }
        
        json << "],";
        json << "\"times\":{";
        json << "\"generation\":" << gen_time << ",";
        json << "\"solving\":" << solve_time;
        json << "},";
        json << "\"start\":[" << start.first << "," << start.second << "],";
        json << "\"end\":[" << end.first << "," << end.second << "]}";
        return json.str();
    }
};

void startWebServer(Maze& maze) {
    int server_fd, new_socket;
    struct sockaddr_in address;
    int addrlen = sizeof(address);
    int opt = 1;
    
    if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) == 0) {
        perror("socket failed");
        exit(EXIT_FAILURE);
    }

    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt))) {
        perror("setsockopt failed");
        exit(EXIT_FAILURE);
    }

    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(PORT);

    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        perror("bind failed");
        exit(EXIT_FAILURE);
    }

    if (listen(server_fd, 3) < 0) {
        perror("listen failed");
        exit(EXIT_FAILURE);
    }

    cout << "Server running on http://localhost:" << PORT << endl;

    while(true) {
        if ((new_socket = accept(server_fd, (struct sockaddr *)&address, (socklen_t*)&addrlen)) < 0) {
            perror("accept");
            exit(EXIT_FAILURE);
        }

        char buffer[1024] = {0};
        read(new_socket, buffer, 1024);

        string response;
        string request(buffer);
        
        // Extract private key from request
        size_t key_pos = request.find("private_key=");
        if(key_pos != string::npos) {
            size_t end_pos = request.find(' ', key_pos);
            string key = request.substr(key_pos + 12, end_pos - (key_pos + 12));
            maze.set_private_key(key);
        }

        if (request.find("GET /data") != string::npos) {
            response = "HTTP/1.1 200 OK\r\n"
                      "Content-Type: application/json\r\n\r\n" 
                      + maze.toJSON();
        }
        else if (request.find("GET /generate") != string::npos) {
            maze.generate();
            response = "HTTP/1.1 200 OK\r\n\r\n";
        }
        else if (request.find("GET /solve") != string::npos) {
            maze.solve();
            response = "HTTP/1.1 200 OK\r\n\r\n";
        }
        else {
            string html = R"DELIM(
<html><head>
<script src="https://cdn.plot.ly/plotly-latest.min.js"></script>
<style>
    .info-box { margin: 10px; padding: 10px; border: 1px solid #ccc; display: inline-block; }
</style>
</head><body>
<div id="mazePlot" style="width:800px;height:800px;"></div>
<div>
    <input type="text" id="privateKey" placeholder="Enter private key">
    <button onclick="updateMaze()">Generate Maze</button>
    <button onclick="solveMaze()">Solve Maze</button>
</div>
<div class="info-box">
    Generation Time: <span id="genTime">0</span>ms<br>
    Solving Time: <span id="solveTime">0</span>ms
</div>
<script>
let mazeData = [];
function updatePlot(data) {
    Plotly.react('mazePlot', [{
        z: mazeData,
        type: 'heatmap',
        colorscale: [[0, 'black'], [0.25, 'white'], [0.5, 'blue'], [0.75, 'red'], [1.0, 'green']],
        showscale: false,
        zmin: 0,
        zmax: 4
    }], {margin: {t:0, b:0, l:0, r:0}});
    
    document.getElementById('genTime').textContent = data.times.generation.toFixed(2);
    document.getElementById('solveTime').textContent = data.times.solving.toFixed(2);
}

function updateMaze() {
    const key = encodeURIComponent(document.getElementById('privateKey').value);
    fetch(`/generate?private_key=${key}`)
        .then(() => fetch('/data'))
        .then(r => r.json())
        .then(data => {
            mazeData = data.maze;
            updatePlot(data);
        });
}

function solveMaze() {
    fetch('/solve').then(() => fetch('/data'))
        .then(r => r.json()).then(data => {
            mazeData = data.maze;
            updatePlot(data);
        });
}

updateMaze();
</script></body></html>
)DELIM";

            response = "HTTP/1.1 200 OK\r\n"
                       "Content-Type: text/html\r\n\r\n" + html;
        }

        write(new_socket, response.c_str(), response.size());
        close(new_socket);
    }
}

int main(int argc, char* argv[]) {
    string key = argc > 1 ? argv[1] : "";
    Maze maze(key);
    startWebServer(maze);
    return 0;
}
