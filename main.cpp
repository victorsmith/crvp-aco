#include <algorithm>
#include <fstream>
#include <iostream>
#include <numeric>
#include <random>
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
    std::mt19937 rng;

    Solution best;
    double best_cost = -1;

public:
    explicit Solver(ProblemSet ps, Config config) : ps(std::move(ps)), config(std::move(config)), rng(std::random_device{}()) {
        // init savings + pheromone matrix
        compute_savings();
        init_pheromone_matrix();
        this->config.num_ants = ps.dimensions;
    }

    void solve() {
        for (auto it = 0; it < config.max_iter; ++it) {
            // start with n tours (depot -> c_i for all customers)
            std::vector<Solution> ants(config.num_ants);

            for (int a = 0; a < config.num_ants; ++a) {
                Solution s = construct_solution();

                // TODO: local search here
                auto cost = solution_cost(s);

                if (cost < best_cost) {
                    best = s;
                    best_cost = cost;
                }

                ants.push_back(s);
            }

            pheromone_update(ants);
        }
    }

private:
    // construct solution per ant
    Solution construct_solution() {
        // generate candidate list of len n/4 (must only contain valid next customers) (3.4.1 + 5.7.7)

        // if no customer can be added w/o making tour infeasible -> clos tour by returning to depot
        // new tour started afterwards if there remaining unvisited customers

        // start with n individual tours
        // merge tours if fesiblie
        // choose next 2 tours to be merge based on random_proportional_rule
        // chhose customers from a candidate list containing (i,j) pairs that correspond to the largest n/4 largest savings

        int N = ps.dimensions;

        // route[i] -> {0, 1, 3, ... } ~ 0 -> 1 -> 3 ....
        Solution routes(N-1);
        // truck_capacity[i] -> space taken up by truck on route i
        std::vector<double> truck_capacity(N-1, 0);
        // maps customer -> route in routes vector (customer can only be visited by 1 route)
        std::vector<int> customer_routes(N, -1);


        for (int c=0; c < N; ++c) {
            // ignore depot
            if (c == ps.depot_idx) continue;

            routes.push_back({c});
            customer_routes[c] = routes.size() - 1; // point to index of route that was just added
            truck_capacity[c-1] = ps.demands[c]; // add demand of customer i to truck on their route
        }

        // L - size of cand list (n/4)
        auto L = (N-1) / 4;

        while (true) {
            std::vector<int> candidate_list;
            std::vector<double> weights;


            // get candidate list
            for (int l = 0; l < L; ++l) {
                auto i = savings[l].i;
                auto j = savings[l].j;
                auto route_i_idx = customer_routes[i];
                auto route_j_idx = customer_routes[j];
                auto c_i_curr_route = routes[route_i_idx];
                auto c_j_curr_route = routes[route_j_idx];

                // already share route -> don't merge
                if (route_i_idx == route_j_idx) continue;

                // check feasability -> can't exceed truck max capacity (D)
                if (truck_capacity[route_i_idx] + truck_capacity[route_j_idx] > ps.capacity) continue;

                // can only merge if i/j are the endpoints of routes[c_i_route_idx] etc.
                if (c_i_curr_route.front() != i && c_i_curr_route.back() != i && c_j_curr_route.front() != j && c_j_curr_route.back() != j) {
                    continue;
                }

                // route is feasible -> compute weight
                // [p_ij]^alpha * [eta_ij]^beta
                auto pher = std::pow(pheromone[i][j], config.alpha);
                auto eta = std::pow(savings[l].value, config.beta);
                auto weight = pher * eta;

                candidate_list.push_back(l);
                weights.push_back(weight);
            }

            // select merge candidate from l best entries -> each entry has a weight assigned
            if (candidate_list.empty()) break;

            // merge which offers highest savings
            int selected = random_proportional_rule(candidate_list, weights);

            // merge routes
            auto i = savings[selected].i;
            auto j = savings[selected].j;
            auto route_i_idx = customer_routes[i];
            auto route_j_idx = customer_routes[j];
            Route route_i = routes[route_i_idx];
            Route route_j = routes[route_j_idx];

            if (route_i.front() == i) std::ranges::reverse(route_i);
            if (route_j.back() == j) std::ranges::reverse(route_j);
            route_i.insert(route_i.end(), route_j.begin(), route_j.end());

            // save update routes state
            for (auto c : route_i) {
                // customer c belongs to route_i (can't be assigned to another route)
                customer_routes[c] = route_i_idx;
            }

            // move all capacity occupied in route j -> i afetetr merge
            // truck prev on route j can be assigned to a different route
            truck_capacity[route_i_idx] += truck_capacity[route_j_idx];
            truck_capacity[route_j_idx] = 0.0;

            routes[route_i_idx] = route_i;
            // route_j has been merge into route_i -> clear route_j
            routes[route_j_idx].clear();
        }

        // update curr solution after merge
        Solution s = routes;
        return s;
    }

    /**
     * Random Proportional Rule:
     * p_ij^k = [p_ij]^alpha * [eta_ij]^beta / sum[l in N_i^k] { [p_il]^alpha * [eta_il]^beta } if j exists in N_i^k
     * N_i^k -> feasible neighbourhood (best n/4 swaps)
     * eta_ij = 1 / d_ij (distance between customers) ~ heuristic value
     * *^k -> index of ant (not exponent)
     * alhpa, beta -> relative influence of pheromone vs heursitic
     *
     * Intuition:
     * - At each construction step -> ant k applies probabilistic action rule to determing which customer to visit next
     * - if alpha = 0, closest customers most likley to be selected
     * - if beta = 0, only random amplification at work (all next steps are determined by pheromones)
     * - just use the numerator as a weight to save computing the denominator.
     *
     * candidate_list -> best L routes which can be merged
     */
    int random_proportional_rule(std::vector<int>& candidate_list, std::vector<double>& weights) {
        std::discrete_distribution<int> dist(weights.begin(), weights.end());
        return candidate_list[dist(rng)];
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
