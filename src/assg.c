/* CMPUT 201 - Assignment 2: A* Search & Dynamic Allocation
 *
 * One file handles both parts:
 *   - If the input starts with '[' it is the MILESTONE (heap / closed list tests).
 *   - Otherwise it is the FINAL SUBMISSION (A* search).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "assg.h"

/* The program prints the start/end/wall lines and "done" in the setup phase
 * (matches the expected output files). */
#define ECHO_SETUP 1

#define INITIAL_CAPACITY 16
#define WALL_FLAG   1
#define CLOSED_FLAG 2

/* ---------- small helper: die cleanly on allocation failure ---------- */
static void out_of_memory(void) {
    fprintf(stderr, "Error: out of memory\n");
    exit(EXIT_FAILURE);
}

/* ====================== Node ====================== */

Node* create_node(int x, int y, int g, int h, Node *parent) {
    Node *n = malloc(sizeof(Node));
    if (n == NULL) out_of_memory();
    n->x = x;
    n->y = y;
    n->g = g;
    n->h = h;
    n->f = g + h;
    n->parent = parent;
    return n;
}

/* ====================== MinHeap ====================== */

/* returns 1 if a has HIGHER priority than b: f, then h, then x, then y */
static int node_less(const Node *a, const Node *b) {
    if (a->f != b->f) return a->f < b->f;
    if (a->h != b->h) return a->h < b->h;
    if (a->x != b->x) return a->x < b->x;
    return a->y < b->y;
}

static void swap_nodes(Node **a, Node **b) {
    Node *t = *a;
    *a = *b;
    *b = t;
}

void heap_init(MinHeap *heap) {
    heap->data = malloc(INITIAL_CAPACITY * sizeof(Node *));
    if (heap->data == NULL) out_of_memory();
    heap->size = 0;
    heap->capacity = INITIAL_CAPACITY;
}

void heapify_up(MinHeap *heap, int index) {
    while (index > 0) {
        int parent = (index - 1) / 2;
        if (node_less(heap->data[index], heap->data[parent])) {
            swap_nodes(&heap->data[index], &heap->data[parent]);
            index = parent;
        } else {
            break;
        }
    }
}

void heapify_down(MinHeap *heap, int index) {
    while (1) {
        int left = 2 * index + 1;
        int right = 2 * index + 2;
        int smallest = index;
        if (left < heap->size && node_less(heap->data[left], heap->data[smallest]))
            smallest = left;
        if (right < heap->size && node_less(heap->data[right], heap->data[smallest]))
            smallest = right;
        if (smallest == index) break;
        swap_nodes(&heap->data[index], &heap->data[smallest]);
        index = smallest;
    }
}

void heap_insert(MinHeap *heap, Node *node) {
    if (heap->size == heap->capacity) {
        int new_cap = heap->capacity * 2;
        Node **tmp = realloc(heap->data, new_cap * sizeof(Node *));
        if (tmp == NULL) out_of_memory();
        heap->data = tmp;
        heap->capacity = new_cap;
    }
    heap->data[heap->size] = node;
    heap->size++;
    heapify_up(heap, heap->size - 1);
}

Node* heap_extract_min(MinHeap *heap) {
    if (heap->size == 0) return NULL;
    Node *min = heap->data[0];
    heap->size--;
    if (heap->size > 0) {
        heap->data[0] = heap->data[heap->size];
        heapify_down(heap, 0);
    }
    return min;
}

int heap_find(const MinHeap *heap, int x, int y) {
    for (int i = 0; i < heap->size; i++) {
        if (heap->data[i]->x == x && heap->data[i]->y == y) return i;
    }
    return -1;
}

void heap_decrease_key(MinHeap *heap, int index, int new_g, int new_h) {
    Node *n = heap->data[index];
    n->g = new_g;
    n->h = new_h;
    n->f = new_g + new_h;
    heapify_up(heap, index);
}


bool heap_is_empty(const MinHeap *heap) {
    return heap->size == 0;
}

/* Frees the nodes still sitting in the heap AND the array itself. */
void heap_free(MinHeap *heap) {
    for (int i = 0; i < heap->size; i++) free(heap->data[i]);
    free(heap->data);
    heap->data = NULL;
    heap->size = 0;
    heap->capacity = 0;
}

/* ====================== Closed List ====================== */

void closed_list_init(ClosedList *list) {
    list->data = malloc(INITIAL_CAPACITY * sizeof(Node *));
    if (list->data == NULL) out_of_memory();
    list->size = 0;
    list->capacity = INITIAL_CAPACITY;
}

void closed_list_add(ClosedList *list, Node *node) {
    if (list->size == list->capacity) {
        int new_cap = list->capacity * 2;
        Node **tmp = realloc(list->data, new_cap * sizeof(Node *));
        if (tmp == NULL) out_of_memory();
        list->data = tmp;
        list->capacity = new_cap;
    }
    list->data[list->size] = node;
    list->size++;
}

bool closed_list_contains(const ClosedList *list, int x, int y) {
    for (int i = 0; i < list->size; i++) {
        if (list->data[i]->x == x && list->data[i]->y == y) return true;
    }
    return false;
}

/* Frees every node in the closed list AND the array itself. */
void closed_list_free(ClosedList *list) {
    for (int i = 0; i < list->size; i++) free(list->data[i]);
    free(list->data);
    list->data = NULL;
    list->size = 0;
    list->capacity = 0;
}

/* ====================== Input helper ====================== */

/* Reads the next non-blank line. Returns 0 at end of input. */
static int next_line(char *buf, int size) {
    while (fgets(buf, size, stdin) != NULL) {
        char *p = buf;
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
        if (*p != '\0') {
            if (p != buf) memmove(buf, p, strlen(p) + 1);
            return 1;
        }
    }
    return 0;
}

/* ====================== Milestone ====================== */

static void run_milestone(char *line, int size) {
    MinHeap open;
    ClosedList closed;
    heap_init(&open);
    closed_list_init(&closed);

    /* line currently holds "[O] Insert:" ; read nodes until "done" */
    while (next_line(line, size)) {
        if (strncmp(line, "done", 4) == 0) break;
        int x, y, g, h;
        if (sscanf(line, "%d , %d , %d , %d", &x, &y, &g, &h) == 4) {
            heap_insert(&open, create_node(x, y, g, h, NULL));
        }
    }

    while (next_line(line, size)) {
        if (strncmp(line, "Commands:", 9) == 0) continue;

        char tag = 0;
        char cmd[32];
        if (sscanf(line, " [%c] %31s", &tag, cmd) != 2) continue;

        int x, y, v;
        if (strcmp(cmd, "Extract") == 0) {
            Node *n = heap_extract_min(&open);
            if (n != NULL) {
                closed_list_add(&closed, n);
                printf("Extracted Node (%d, %d), f = %d, g = %d, h = %d\n",
                       n->x, n->y, n->f, n->g, n->h);
            }
        } else if (strcmp(cmd, "IsEmpty") == 0) {
            int empty = (tag == 'O') ? heap_is_empty(&open) : (closed.size == 0);
            printf(empty ? "True\n" : "False\n");
        } else if (strcmp(cmd, "Find") == 0) {
            if (sscanf(line, " [%*c] Find ( %d , %d )", &x, &y) == 2) {
                int found = (tag == 'O') ? (heap_find(&open, x, y) != -1)
                                         : closed_list_contains(&closed, x, y);
                printf("Node (%d, %d) has %sbeen found\n", x, y, found ? "" : "not ");
            }
        } else if (strcmp(cmd, "DecreaseKey") == 0) {
            if (sscanf(line, " [%*c] DecreaseKey ( %d , %d ) , new_g = %d", &x, &y, &v) == 3) {
                int idx = heap_find(&open, x, y);
                if (idx == -1) {
                    printf("Node (%d, %d) has not been found\n", x, y);
                } else {
                    int old_h = open.data[idx]->h;
                    heap_decrease_key(&open, idx, v, old_h);
                    printf("Decreased key for Node (%d, %d): f = %d, g = %d, h = %d\n",
                           x, y, v + old_h, v, old_h);
                }
            }
        }
    }

    heap_free(&open);
    closed_list_free(&closed);
}

/* ====================== Final submission: A* ====================== */

typedef struct {
    long long x, y, w, h;
} Wall;

static int manhattan(long long x1, long long y1, long long x2, long long y2) {
    long long dx = x1 > x2 ? x1 - x2 : x2 - x1;
    long long dy = y1 > y2 ? y1 - y2 : y2 - y1;
    return (int)(dx + dy);
}


/* Calculate terrain weight based on distance from the goal */
static int terrain_weight(int h, int hmax) {
    if (hmax == 0) {
        return 5;
    }

    return (5 * hmax - 4 * h) / hmax;
}

/* Calculate Weighted A* priority */
static int weighted_f(int g, int h, int hmax) {
    int w = terrain_weight(h, hmax);
    return g + w * h;
}

/* Decrease key using Weighted A* priority */
static void heap_decrease_key_weighted(
    MinHeap *heap, int index, int new_g, int new_h, int hmax
) {
    Node *n = heap->data[index];

    n->g = new_g;
    n->h = new_h;
    n->f = weighted_f(new_g, new_h, hmax);

    heapify_up(heap, index);
}

static void run_astar(char *line, int size) {
    int sx, sy, ex, ey;

    /* line already holds the start coordinates */
    printf("Start:\n");
    if (sscanf(line, " ( %d , %d )", &sx, &sy) != 2) return;
#if ECHO_SETUP
    printf("(%d, %d)\n", sx, sy);
#endif

    printf("End:\n");
    if (!next_line(line, size) || sscanf(line, " ( %d , %d )", &ex, &ey) != 2) return;
#if ECHO_SETUP
    printf("(%d, %d)\n", ex, ey);
#endif

    printf("Walls:\n");
    Wall *walls = NULL;
    int wall_count = 0, wall_cap = 0;
    while (next_line(line, size)) {
        if (strncmp(line, "done", 4) == 0) break;
        int wx, wy, ww, wh;
        if (sscanf(line, " ( %d , %d ) , %d , %d", &wx, &wy, &ww, &wh) != 4) continue;
#if ECHO_SETUP
        printf("(%d, %d), %d, %d\n", wx, wy, ww, wh);
#endif
        if (wall_count == wall_cap) {
            int new_cap = wall_cap == 0 ? 8 : wall_cap * 2;
            Wall *tmp = realloc(walls, new_cap * sizeof(Wall));
            if (tmp == NULL) { free(walls); out_of_memory(); }
            walls = tmp;
            wall_cap = new_cap;
        }
        walls[wall_count].x = wx;
        walls[wall_count].y = wy;
        walls[wall_count].w = ww;
        walls[wall_count].h = wh;
        wall_count++;
    }
#if ECHO_SETUP
    printf("done\n");
#endif

    /* ---- bounding rectangle (long long avoids int overflow) ---- */
    long long min_x = sx, max_x = sx, min_y = sy, max_y = sy;
    if (ex < min_x) min_x = ex;
    if (ex > max_x) max_x = ex;
    if (ey < min_y) min_y = ey;
    if (ey > max_y) max_y = ey;
    for (int i = 0; i < wall_count; i++) {
        long long x2 = walls[i].x + walls[i].w - 1;
        long long y2 = walls[i].y + walls[i].h - 1;
        if (walls[i].x < min_x) min_x = walls[i].x;
        if (walls[i].y < min_y) min_y = walls[i].y;
        if (x2 > max_x) max_x = x2;
        if (y2 > max_y) max_y = y2;
    }
    long long width = max_x - min_x + 1;
    long long height = max_y - min_y + 1;
    /* Calculate Hmax using the four bounding-box corners */
    int h_sw = manhattan(min_x, min_y, ex, ey);
    int h_se = manhattan(max_x, min_y, ex, ey);
    int h_nw = manhattan(min_x, max_y, ex, ey);
    int h_ne = manhattan(max_x, max_y, ex, ey);

    int hmax = h_sw;

    if (h_se > hmax) {
        hmax = h_se;
    }
    if (h_nw > hmax) {
        hmax = h_nw;
    }
    if (h_ne > hmax) {
        hmax = h_ne;
    }
    printf("SW Corner:\n(%d, %d), %lld, %lld\n", (int)min_x, (int)min_y, width, height);

    /* ---- grid: one byte per cell, flags for wall / closed ---- */
    unsigned char *grid = calloc((size_t)(width * height), 1);
    if (grid == NULL) { free(walls); out_of_memory(); }
    for (int i = 0; i < wall_count; i++) {
        for (long long yy = walls[i].y; yy < walls[i].y + walls[i].h; yy++) {
            for (long long xx = walls[i].x; xx < walls[i].x + walls[i].w; xx++) {
                grid[(yy - min_y) * width + (xx - min_x)] |= WALL_FLAG;
            }
        }
    }
    free(walls);

    printf("Start Search:\n");

    MinHeap open;
    ClosedList closed;
    heap_init(&open);
    closed_list_init(&closed);
    Node *start = create_node(sx, sy, 0, manhattan(sx, sy, ex, ey), NULL);
    start->f = weighted_f(start->g, start->h, hmax);
    heap_insert(&open, start);

    static const int dx[4] = {-1, 1, 0, 0};   /* left, right, top, bottom */
    static const int dy[4] = {0, 0, 1, -1};
    Node *goal = NULL;

    while (1) {
        if (heap_is_empty(&open)) {      /* nothing left to explore: failure */
            printf("F");
            break;
        }
        Node *cur = heap_extract_min(&open);
        closed_list_add(&closed, cur);
        grid[(cur->y - min_y) * width + (cur->x - min_x)] |= CLOSED_FLAG;
        printf("(%d, %d)\n", cur->x, cur->y);

        if (cur->x == ex && cur->y == ey) {
            printf("G\n");
            goal = cur;
            break;
        }

        for (int d = 0; d < 4; d++) {
            long long nx = (long long)cur->x + dx[d];
            long long ny = (long long)cur->y + dy[d];
            if (nx < min_x || nx > max_x || ny < min_y || ny > max_y) continue;
            unsigned char cell = grid[(ny - min_y) * width + (nx - min_x)];
            if (cell & WALL_FLAG) continue;
            if (cell & CLOSED_FLAG) continue;   /* same answer as closed_list_contains */

            int g = cur->g + 1;
            int h = manhattan(nx, ny, ex, ey);
            int idx = heap_find(&open, (int)nx, (int)ny);
            if (idx == -1) {
                Node *next = create_node((int)nx, (int)ny, g, h, cur);
                next->f = weighted_f(g, h, hmax);
                heap_insert(&open, next);
            } else if (g < open.data[idx]->g) {
                open.data[idx]->parent = cur;
                heap_decrease_key_weighted(&open, idx, g, h, hmax);

            }
        }
        if (!heap_is_empty(&open)) {
        printf("P\n");
}
    }

    if (goal != NULL) {
        int len = 0;
        for (Node *n = goal; n != NULL; n = n->parent) len++;
        Node **path = malloc(len * sizeof(Node *));
        if (path == NULL) out_of_memory();
        int i = len - 1;
        for (Node *n = goal; n != NULL; n = n->parent) path[i--] = n;
        printf("Path:\n");
        for (i = 0; i < len; i++) {
            printf("%s(%d, %d)", i == 0 ? "" : " ", path[i]->x, path[i]->y);
        }
        free(path);
    }

    heap_free(&open);
    closed_list_free(&closed);
    free(grid);
}

/* ====================== main ====================== */

int main(void) {
    char line[256];
    if (!next_line(line, sizeof(line))) return 0;
    if (line[0] == '[') run_milestone(line, sizeof(line));
    else run_astar(line, sizeof(line));
    return 0;
}