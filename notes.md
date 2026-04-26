# Sources

n - num_customers
c_0 -> depot
c_i -> customer
b_i -> customer demand
d_ij -> distance between customers i and j
B -> capacity of all veichles in fleet

Assumptions:
1) Each customer served exactly once
2) Route of each veichle starts + ends at depot (c_0)
3) Total demand covered by each veichle <= B

Subproblems:
1) Binpacking Problem -> Pack customers into an a priori unknonwn number of routes (bins)
2) For each route -> find shortest tour visiting all customers assigned to the route which has been found

## AS_rank CVRP && AS_rank CVRPsav
### Construction graph:
- 1 component for each customer
- 1 compoinent for depot

### Constraints:
- Each customer visited exactly once
- Veichle capacity (B) not exceeded

### Pheromone Trails:
- p_ij: associated only with connections
- Refer to desirability of visiting customer j directly after customer i

### Heuristic Information
- Savings Heuristic (Clarke & Wright, 1964)
- Start from a solution with 1 seperate tour per customer (n tours)
- CRVPsav:
  - s_ij = d_i0 + d_0j - d_ij
  - computed for for each pair of customer (i,j)
  - savings algorithm combines customers into tours using typical greedy stratergy (TODO: expand [])
- CRVP:
  - n_ij = d_io + d_0j - g * d_ij + f * abs(d_i0 - d_0j)
  - g = f = 2
- TODO: Explain Figure 5.1 in write up or here

### Solution Construction

#### AS_rank-CVRP
- Anst build solution using same probabilistic rule as in AS (eq 3.2)
- During solution construction:
  - ansts choose next customer among feasible customers in a candidate list (len = n/4) (section 3.4.1 + 5.7.7)
  - If no customer can be added w/o making tour infeasible
    - tour closed by returning to depot 
    - new tour started if there are unvisited customer lef
    
#### AS_rank-CVRPsav
- Follow main steps of savings algorithms in solution construction
- start with n tours -> merges tours as long if feasible
- ants choose next 2 tours to be merged based on random proportional action choice rule of A (3.2)
- at each construction step -> choose customers from candidate list that consists of (i,j) pairs 
corresponding to n/4 largest savings in n/4

### Pheromone Update
#### AS_rank-CVRP + AS_rank-CVRPsav
- AS_rank based update (eqn 3.8)

### Local Search

#### AS_rank-CVRP
- 2-opt

#### AS_rank-CVRPsav
- apply local search based on an exchange move between tours
  - exchange move = eachange 2 customers from 2 diff routes
- improve resulting rours by applying 2-opt

### Results
- CVRPsav performs better

### Questions/TODO's
[] Grok the local search in AS_rank-CVRPsav
[]  