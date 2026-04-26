#include <fstream>
#include <iostream>
#include <vector>

/**
 * - Write parser for easy data set
 * - Write up easy functions (from book def)
 * - Write local search
 */

struct Coord {
    int x;
    int y;
};

struct ProblemSet {
    std::string name;
    std::string comment;
    std::string type;
    int dimensions;
    std::string edge_weight_type;
    int capacity;
    // Index corresponds to node for all vectors belwo
    std::vector<Coord> node_coords;
    std::vector<int> demands;
    int depot_idx;
};


// Trim helper
static std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

ProblemSet parse_problem(const std::string &file_path) {
    std::ifstream file(file_path);
    ProblemSet ps;
    std::string line;

    while (std::getline(file, line)) {
        line = trim(line);

        if (line.find("NODE_COORD_SECTION") != std::string::npos) break;

        auto delim = line.find(":");
        if (delim == std::string::npos) continue;

        std::string label = trim(line.substr(0, delim));
        std::string value = trim(line.substr(delim + 1));

        if (label == "NAME") ps.name = value;
        else if (label == "COMMENT") ps.comment = value;
        else if (label == "TYPE") ps.type = value;
        else if (label == "DIMENSION") ps.dimensions = std::stoi(value);
        else if (label == "EDGE_WEIGHT_TYPE") ps.edge_weight_type = value;
        else if (label == "CAPACITY") ps.capacity = std::stoi(value);
    }

    ps.node_coords.resize(ps.dimensions);
    ps.demands.resize(ps.dimensions);

    // parse coords
    for (auto i = 0; i < ps.dimensions; ++i) {
        int idx, x, y;
        file >> idx >> x >> y;
        ps.node_coords[idx - 1] = {x, y};
    }

    // skip DEMAND_SECTION label
    std::getline(file, line);
    std::getline(file, line);

    // parse customer demands
    for (auto i = 0; i < ps.dimensions; ++i) {
        int idx, demand;
        file >> idx >> demand;
        ps.demands[idx - 1] = demand;
    }

    // skip DEPOT_SECTION label
    std::getline(file, line);
    std::getline(file, line);

    file >> ps.depot_idx;
    ps.depot_idx -= 1;

    return ps;
}

void log_problem_set(ProblemSet &ps) {
    std::print("Name: {} | Comment: {} | Type: {} | Dimensions: {} | EdgeType: {} | Capacity {} | Depot Idx {}\n",
        ps.name, ps.comment, ps.type,
        ps.dimensions, ps.edge_weight_type, ps.capacity, ps.depot_idx);

    std::print("Node Coords\n");
    for (auto i = 0; i < ps.node_coords.size(); ++i) {
        std::print("Idx {}: ({}, {}) | d = {}\n", i, ps.node_coords[i].x, ps.node_coords[i].y, ps.demands[i]);
    }
}

int main(int argc, char *argv[]) {

    if (argc < 2) {
        std::print("./crvp_aco <dataset_path> [output_file]");
        return 0;
    }

    // TODO: Make dynamic for all datasets tested later
    std::string dataset_path = std::format("../A/{}", argv[1]);

    // Results file to write to
    std::string output_file = "../results.txt";
    std::ofstream results(output_file, std::ios::app);

    auto problem_set = parse_problem(dataset_path);
    log_problem_set(problem_set);

    return 0;
}
