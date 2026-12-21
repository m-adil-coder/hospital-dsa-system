#ifndef GRAPH_H
#define GRAPH_H

#include <string>
#include <vector>
#include <utility>
#include <limits>
#include <algorithm>

using namespace std;

struct RouteResult {
    bool found;
    double totalDistanceKm;
    vector<int> pathIndices;
    vector<string> pathNames;
};

// Weighted Undirected Graph using Adjacency List + Dijkstra's Shortest Path
// Locations in Faisalabad (0 to 7):
// 0: Civil Hospital, 1: Jaranwala Road, 2: Clock Tower, 3: Susan Road,
// 4: Peoples Colony, 5: D-Ground, 6: Batala Colony, 7: Allied Mor
class Graph {
private:
    static const int NUM_LOCATIONS = 8;
    vector<string> locationNames;
    vector<vector<pair<int, double>>> adjList;

    void addEdge(int u, int v, double weightKm) {
        adjList[u].push_back({v, weightKm});
        adjList[v].push_back({u, weightKm});
    }

public:
    Graph() {
        locationNames = {
            "Civil Hospital",
            "Jaranwala Road",
            "Clock Tower",
            "Susan Road",
            "Peoples Colony",
            "D-Ground",
            "Batala Colony",
            "Allied Mor"
        };
        adjList.resize(NUM_LOCATIONS);

        // Road network with distances in kilometers
        addEdge(0, 1, 2.5); // Civil Hospital <-> Jaranwala Road
        addEdge(0, 2, 1.8); // Civil Hospital <-> Clock Tower
        addEdge(0, 7, 4.2); // Civil Hospital <-> Allied Mor
        addEdge(1, 3, 3.1); // Jaranwala Road <-> Susan Road
        addEdge(1, 4, 2.7); // Jaranwala Road <-> Peoples Colony
        addEdge(2, 4, 3.0); // Clock Tower <-> Peoples Colony
        addEdge(2, 6, 4.5); // Clock Tower <-> Batala Colony
        addEdge(3, 5, 1.9); // Susan Road <-> D-Ground
        addEdge(4, 5, 2.2); // Peoples Colony <-> D-Ground
        addEdge(4, 6, 2.8); // Peoples Colony <-> Batala Colony
        addEdge(5, 6, 3.4); // D-Ground <-> Batala Colony
        addEdge(6, 7, 3.9); // Batala Colony <-> Allied Mor
        addEdge(3, 7, 5.1); // Susan Road <-> Allied Mor
    }

    vector<string> getLocations() const {
        return locationNames;
    }

    // Dijkstra's Shortest Path from source (0: Civil Hospital) to destination
    // Time Complexity: O(V^2 + E) — clean, no std::priority_queue used
    RouteResult findShortestRoute(int destination, int source = 0) const {
        RouteResult res;
        res.found = false;
        res.totalDistanceKm = 0.0;

        if (source < 0 || source >= NUM_LOCATIONS ||
            destination < 0 || destination >= NUM_LOCATIONS) {
            return res;
        }

        const double INF = numeric_limits<double>::infinity();
        vector<double> dist(NUM_LOCATIONS, INF);
        vector<int> parent(NUM_LOCATIONS, -1);
        vector<bool> visited(NUM_LOCATIONS, false);

        dist[source] = 0.0;

        for (int i = 0; i < NUM_LOCATIONS; ++i) {
            int u = -1;
            double bestDist = INF;
            for (int v = 0; v < NUM_LOCATIONS; ++v) {
                if (!visited[v] && dist[v] < bestDist) {
                    bestDist = dist[v];
                    u = v;
                }
            }

            if (u == -1 || bestDist == INF) break;
            visited[u] = true;

            if (u == destination) break;

            for (const auto& edge : adjList[u]) {
                int v = edge.first;
                double w = edge.second;
                if (!visited[v] && dist[u] + w < dist[v]) {
                    dist[v] = dist[u] + w;
                    parent[v] = u;
                }
            }
        }

        if (dist[destination] == INF) {
            return res;
        }

        res.found = true;
        res.totalDistanceKm = dist[destination];

        for (int curr = destination; curr != -1; curr = parent[curr]) {
            res.pathIndices.push_back(curr);
        }
        reverse(res.pathIndices.begin(), res.pathIndices.end());

        for (int idx : res.pathIndices) {
            res.pathNames.push_back(locationNames[idx]);
        }

        return res;
    }
};

#endif
