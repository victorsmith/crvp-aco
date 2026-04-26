#include <algorithm>
#include <fstream>
#include <iostream>
#include <numeric>
#include <vector>

/**
 * [X] Write parser for easy data set
 * - Write up easy functions (from book def)
    * [X] Pheromone update stuff
    * [X] Initialization code
    * []
 * - Write local search
 * - Refactor into classes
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

// Euclidian dist between 2 customer coords
double compute_distance(Coord i, Coord j) {
    double dx = i.x - j.x;
    double dy = i.y - j.y;
    return std::sqrt(dx * dx + dy * dy);
}


struct Saving {
    int i, j;
    double value;
};

// customer indexes along route
using Route = std::vector<int>;

// all routes taken in given solution
using Solution = std::vector<Route>;

struct Config {
    int max_iter = 100;
    int num_ants = 10;
    int w = 6;
    double alpha = 1.0;
    double beta = 5.0;
    double rho = 0.1;
    double init_pheromone = 1.0;
    bool local_search = true;
};

class Solver {
    ProblemSet ps;
    Config config;
    std::vector<std::vector<double>> pheromone;
    std::vector<Saving> savings;

    Solution best;

public:
    explicit Solver(ProblemSet ps, Config config) : ps(std::move(ps)), config(std::move(config)) {
        // init savings + pheromone matrix
        compute_savings();
        init_pheromone_matrix();
    }

    void solve() {
        for (auto it = 0; it < config.max_iter; ++it) {
        }
    }

private:
    // construct solution per ant
    Solution construct_solution() {
    }

    void pheromone_update(std::vector<Solution>& ants) {
        evaporate_pheromone();
        // find rank of ants
        auto ranked_ants = rank_ants(ants);
        // deposit
        deposit_pheromone(ants, ranked_ants);
    }

    /**
     * Equation 3.1:
     * p_ij = (1 - rho) * p_ij for all i,j
     */
    void evaporate_pheromone() {
        for (auto i = 0; i < ps.dimensions; ++i) {
            for (auto j = 0; j < ps.dimensions; ++j) {
                pheromone[i][j] = (1 - config.rho) * pheromone[i][j];
            }
        }
    }

    /**
     * ants are ranked by increasing tour length
     */
    std::vector<int> rank_ants(std::vector<Solution>& ants) {
        // Create list of ant indexes
        std::vector<int> ranked_ants(ants.size());
        std::iota(ranked_ants.begin(), ranked_ants.end(), 1);

        // sort indexes based on ants tour length
        // a, b -> indexes of ant corresponding to a solution (group of routes)
        std::ranges::sort(ranked_ants, [&](const auto& a, const auto& b) {
            return solution_cost(ants[a]) > solution_cost(ants[b]);
        });

        return ranked_ants;
    }

    /**
     * Equation 3.8 - ACO Book
     * p_ij = p_ij + sum[r=1, w-1]{ (w - r) delta p_ij^r } + w * delta p_ij ^ bs
     * r -> rank of ant
     * w -> number of elite ants
     * p_ij^bs -> deposit of best ant
     * p_ij^r -> deposit of ant with rank r
     * C^r -> total length of route for ant with rank r
     * C^bs -> total length of route for best ants solution (across all iterations so far)
     * delta p_ij^r = 1 / C^r
     * delta p_ij ^ bs = 1 / C^bs
     *
     * Explanation:
     * - ants sorted by increasing tour lenght
     * - quanity of an ants pheromone deposits is weighted according to the rank (r) of ant
     * - ties can be solved randomly or lexographically
     * - only (w-1) best ranked ants + best ant are allowed to deposit pheromone
     * - best so far tour gives strongest feedback (weight w)
     * -
     */
    void deposit_pheromone(std::vector<Solution>& ants, std::vector<int>& ranked_ant_idxs) {

        // desposit global best ants pheromone
        if (!best.empty()) {
            // C^bs
            auto best_cost = solution_cost(best);
            // w * delta p_ij ^ bs = w / C^bs
            auto deposit = config.w / best_cost;

            for (auto r=0; r < best.size(); ++r) {
                auto route_customers = best[r];
                auto prev_c = ps.depot_idx;

                for (auto c : route_customers) {
                    pheromone[c][prev_c] += deposit;
                    pheromone[prev_c][c] += deposit;
                    prev_c = c;
                }

                pheromone[ps.depot_idx][prev_c];
                pheromone[prev_c][ps.depot_idx];
            }
        }


        // best (w-1) ants allowed to deposit pheromone (weighted by their rank)
        // exclude best (rank = 0)
        // sum[r=1, w-1]{ (w - r) delta p_ij^r }
        for (int rank = 1; rank < (config.w - 1); ++rank) {
            auto ant_r_sol = ants[rank];
            // C^r
            auto cost_r = solution_cost(ant_r_sol);
            // (w - r) delta p_ij^r  = (w - r) / C^r
            auto deposit = (config.w - rank) / cost_r;

            // TODO: duplicate code -> refacotr later []
            for (auto r=0; r < best.size(); ++r) {
                auto route_customers = best[r];
                auto prev_c = ps.depot_idx;

                for (auto c : route_customers) {
                    pheromone[c][prev_c] += deposit;
                    pheromone[prev_c][c] += deposit;
                    prev_c = c;
                }

                pheromone[ps.depot_idx][prev_c];
                pheromone[prev_c][ps.depot_idx];
            }
        }

    }


    // compute cost (lenght) of all routes in solution
    double solution_cost(Solution& s) {
        double cost = 0.0;

        for (int r = 0; r < s.size(); ++r) {
            // s[r] -> route in solution
            cost += route_cost(s[r]);
        }

        return cost;
    }

    double route_cost(const Route& r) {
       if (r.empty()) return 0.0;

        double cost = 0.0;
        // depot -> 1st customer
        cost += compute_distance(ps.node_coords[0], ps.node_coords[r.front()]);
        // last customer -> depot
        cost += compute_distance(ps.node_coords[r.back()], ps.node_coords[0]);
        // tour (1 -> n-1)
        for (auto i = 0; i < r.size()-1; ++i) {
            cost += compute_distance(ps.node_coords[r[i]], ps.node_coords[r[i+1]]);
        }

        return cost;
    }


    /**
     * s_ij = d_i0 + d_0j - d_ij
     * Computed for each pair of customer (i,j)
     */
    void compute_savings() {
        std::vector<Saving> temp;
        for (int i = 0; i < ps.dimensions; ++i) {
            for (int j = i+1; j <= ps.dimensions; ++j) {
                const double d_i0 = compute_distance(ps.node_coords[i], ps.node_coords[0]);
                const double d_0j = compute_distance(ps.node_coords[0], ps.node_coords[j]);
                const double d_ij = compute_distance(ps.node_coords[i], ps.node_coords[j]);
                const double s_ij = d_i0 + d_0j - d_ij;
                temp.push_back({i, j, s_ij});
            }
        }

        // sort -> save in class
        // https://stackoverflow.com/questions/5122804/how-to-sort-with-a-lambda
        std::ranges::sort(temp, [](const auto& a, const auto& b) { return a.value > b.value;});

        // save sorted savings vals for later use
        this->savings = temp;
    }

    // Init pheromone to 1
    void init_pheromone_matrix() {
        pheromone.assign(ps.dimensions, std::vector<double>(ps.dimensions, config.init_pheromone));
    }
};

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
