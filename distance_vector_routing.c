#include <stdio.h>

#define MAX_NODES 10
#define INF 1000000

typedef struct {
    int num_nodes;
    int distance[MAX_NODES][MAX_NODES];
    int next_hop[MAX_NODES][MAX_NODES];
} DistanceVector;

static void initialize(DistanceVector *dvr, int nodes) {
    dvr->num_nodes = nodes;
    for (int i = 0; i < nodes; ++i) {
        for (int j = 0; j < nodes; ++j) {
            dvr->distance[i][j] = (i == j) ? 0 : INF;
            dvr->next_hop[i][j] = (i == j) ? i : -1;
        }
    }
}

static void add_edge(DistanceVector *dvr, int source, int destination, int cost) {
    if (source < 0 || destination < 0 || source >= dvr->num_nodes || destination >= dvr->num_nodes) {
        printf("Invalid edge (%d, %d)\n", source, destination);
        return;
    }
    dvr->distance[source][destination] = cost;
    dvr->distance[destination][source] = cost;
    dvr->next_hop[source][destination] = destination;
    dvr->next_hop[destination][source] = source;
}

static void print_distance_matrix(const DistanceVector *dvr) {
    printf("\n============================================================\n");
    printf("Distance Matrix (Cost between nodes)\n");
    printf("============================================================\n     ");
    for (int i = 0; i < dvr->num_nodes; ++i) {
        printf("%6d", i);
    }
    printf("\n------------------------------------------------------------\n");
    for (int i = 0; i < dvr->num_nodes; ++i) {
        printf("%4d |", i);
        for (int j = 0; j < dvr->num_nodes; ++j) {
            if (dvr->distance[i][j] >= INF) {
                printf("%6s", "INF");
            } else {
                printf("%6d", dvr->distance[i][j]);
            }
        }
        printf("\n");
    }
    printf("============================================================\n\n");
}

static void print_routing_table(const DistanceVector *dvr, int node) {
    printf("\n============================================================\n");
    printf("Routing Table for Node %d\n", node);
    printf("============================================================\n");
    printf("%-15s %-10s %-15s\n", "Destination", "Cost", "Next Hop");
    printf("------------------------------------------------------------\n");
    for (int dest = 0; dest < dvr->num_nodes; ++dest) {
        if (dest == node) {
            continue;
        }
        if (dvr->distance[node][dest] >= INF) {
            printf("%-15d %-10s %-15s\n", dest, "INF", "-");
        } else {
            printf("%-15d %-10d %-15d\n", dest, dvr->distance[node][dest], dvr->next_hop[node][dest]);
        }
    }
    printf("============================================================\n\n");
}

static void print_all_routing_tables(const DistanceVector *dvr) {
    for (int i = 0; i < dvr->num_nodes; ++i) {
        print_routing_table(dvr, i);
    }
}

static int update_routing_tables(DistanceVector *dvr) {
    int iteration = 0;
    int updated;
    printf("\n=== Distance Vector Routing Algorithm ===\n\n");
    do {
        updated = 0;
        ++iteration;
        printf("Iteration %d:\n", iteration);
        for (int i = 0; i < dvr->num_nodes; ++i) {
            for (int j = 0; j < dvr->num_nodes; ++j) {
                if (i == j) {
                    continue;
                }
                for (int k = 0; k < dvr->num_nodes; ++k) {
                    if (k == i || k == j) {
                        continue;
                    }
                    if (dvr->distance[i][k] >= INF || dvr->distance[k][j] >= INF) {
                        continue;
                    }
                    int new_distance = dvr->distance[i][k] + dvr->distance[k][j];
                    if (new_distance < dvr->distance[i][j]) {
                        dvr->distance[i][j] = new_distance;
                        dvr->next_hop[i][j] = dvr->next_hop[i][k];
                        updated = 1;
                        printf("  Node %d -> Node %d: Updated distance to %d via Node %d\n", i, j, new_distance, k);
                    }
                }
            }
        }
        if (!updated) {
            printf("  No updates - Converged!\n");
        }
    } while (updated);
    printf("\nConverged after %d iteration(s).\n", iteration);
    return iteration;
}

static void run_example(void) {
    DistanceVector dvr;
    initialize(&dvr, 4);

    add_edge(&dvr, 0, 1, 1);
    add_edge(&dvr, 0, 2, 3);
    add_edge(&dvr, 1, 3, 2);
    add_edge(&dvr, 2, 3, 1);

    printf("\n============================================================\n");
    printf("Distance Vector Routing Algorithm - KTU CN Lab\n");
    printf("============================================================\n\n");
    printf("Example: 4-Node Network Topology\n");
    printf("------------------------------------------------------------\n");
    printf("  Node 0 -- 1 -- Node 1\n");
    printf("    |             |\n");
    printf("    3             2\n");
    printf("    |             |\n");
    printf("  Node 2 -- 1 -- Node 3\n");
    printf("------------------------------------------------------------\n");

    printf("\nInitial Distance Matrix:\n");
    print_distance_matrix(&dvr);

    update_routing_tables(&dvr);

    printf("\nFinal Distance Matrix:\n");
    print_distance_matrix(&dvr);

    print_all_routing_tables(&dvr);
}

static void clear_stdin(void) {
    int ch;
    while ((ch = getchar()) != '\n' && ch != EOF) {
        // discard
    }
}

static void run_custom_network(void) {
    int nodes, edges;
    DistanceVector dvr;

    printf("\n============================================================\n");
    printf("Custom Network Configuration\n");
    printf("============================================================\n\n");

    printf("Enter number of nodes (max %d): ", MAX_NODES);
    if (scanf("%d", &nodes) != 1 || nodes <= 0 || nodes > MAX_NODES) {
        printf("Invalid number of nodes.\n");
        clear_stdin();
        return;
    }

    initialize(&dvr, nodes);

    printf("Enter number of connections: ");
    if (scanf("%d", &edges) != 1 || edges < 0) {
        printf("Invalid number of connections.\n");
        clear_stdin();
        return;
    }

    for (int i = 0; i < edges; ++i) {
        int source, destination, cost;
        printf("Connection %d (source destination cost): ", i + 1);
        if (scanf("%d %d %d", &source, &destination, &cost) != 3) {
            printf("Invalid input.\n");
            clear_stdin();
            return;
        }
        add_edge(&dvr, source, destination, cost);
    }

    printf("\nInitial Distance Matrix:\n");
    print_distance_matrix(&dvr);

    update_routing_tables(&dvr);

    printf("\nFinal Distance Matrix:\n");
    print_distance_matrix(&dvr);

    print_all_routing_tables(&dvr);
}

int main(void) {
    run_example();

    clear_stdin();
    printf("Would you like to create a custom network? (y/n): ");
    char choice = (char)getchar();
    if (choice == 'y' || choice == 'Y') {
        run_custom_network();
    }

    return 0;
}
