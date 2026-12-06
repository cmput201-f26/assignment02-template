/* a2 A* pathfinding.
 * pass --weighted for the extension version.
 */
#include <ctype.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assg.h"

#ifndef WEIGHTED_ASTAR
#define WEIGHTED_ASTAR 0
#endif

#define INITIAL_CAPACITY 16
#define MAX_LINE_VALUES 8

typedef struct {
    long long x;
    long long y;
    long long width;
    long long height;
} Wall;

typedef struct {
    Wall *items;
    size_t count;
    size_t capacity;
} WallList;

typedef struct {
    long long min_x;
    long long min_y;
    long long max_x;
    long long max_y;
    long long width;
    long long height;
    const WallList *walls;
} Grid;

typedef struct {
    char *text;
    size_t capacity;
} LineBuffer;

/* left, right, top, bottom */
static const int dx[4] = {-1, 1, 0, 0};
static const int dy[4] = {0, 0, 1, -1};

static bool weighted_costs = false;
static long long h_max = 0; /* filled in right before the search starts */

static int clamp_to_int(long long value) {
    if (value > INT_MAX) {
        return INT_MAX;
    }
    if (value < INT_MIN) {
        return INT_MIN;
    }
    return (int)value;
}

static long long manhattan(long long x1, long long y1, long long x2, long long y2) {
    long long d1 = x1 - x2;
    long long d2 = y1 - y2;
    if (d1 < 0) {
        d1 = -d1;
    }
    if (d2 < 0) {
        d2 = -d2;
    }
    return d1 + d2;
}

// 5 at the goal (h == 0), down to 1 when h == h_max
static long long terrain_weight(long long h) {
    if (h_max <= 0 || h <= 0) {
        return 5;
    }
    if (h >= h_max) {
        return 1;
    }
    return 5 - (4 * h + h_max - 1) / h_max;
}

static int calc_f(int g, int h) {
    long long w = weighted_costs ? terrain_weight(h) : 1;
    return clamp_to_int((long long)g + w * h);
}

Node *create_node(int x, int y, int g, int h, Node *parent) {
    Node *node = malloc(sizeof *node);
    node->x = x;
    node->y = y;
    node->g = g;
    node->h = h;
    node->f = calc_f(g, h);
    node->parent = parent;
    return node;
}

// compare f, then h, then x, then y - spec says this exact order
static bool comes_before(const Node *a, const Node *b) {
    if (a->f != b->f) {
        return a->f < b->f;
    }
    if (a->h != b->h) {
        return a->h < b->h;
    }
    if (a->x != b->x) {
        return a->x < b->x;
    }
    return a->y < b->y;
}

void heap_init(MinHeap *heap) {
    heap->capacity = INITIAL_CAPACITY;
    heap->size = 0;
    heap->data = malloc(heap->capacity * sizeof *heap->data);
}

void heap_insert(MinHeap *heap, Node *node) {
    if (heap->size == heap->capacity) {
        heap->capacity *= 2;
        heap->data = realloc(heap->data, heap->capacity * sizeof *heap->data);
    }
    heap->data[heap->size] = node;
    heap->size++;
    heapify_up(heap, heap->size - 1);
}

Node *heap_extract_min(MinHeap *heap) {
    if (heap_is_empty(heap)) {
        return NULL;
    }
    Node *min = heap->data[0];
    heap->size--;
    if (heap->size > 0) {
        heap->data[0] = heap->data[heap->size];
        heapify_down(heap, 0);
    }
    return min;
}

void heapify_up(MinHeap *heap, int index) {
    while (index > 0) {
        int parent = (index - 1) / 2;
        if (!comes_before(heap->data[index], heap->data[parent])) {
            break;
        }
        Node *temp = heap->data[index];
        heap->data[index] = heap->data[parent];
        heap->data[parent] = temp;
        index = parent;
    }
}

void heapify_down(MinHeap *heap, int index) {
    long long left = 2LL * index + 1;
    long long right = left + 1;
    int smallest = index;
    if (left < heap->size && comes_before(heap->data[left], heap->data[smallest])) {
        smallest = (int)left;
    }
    if (right < heap->size && comes_before(heap->data[right], heap->data[smallest])) {
        smallest = (int)right;
    }
    if (smallest == index) {
        return;
    }
    Node *temp = heap->data[index];
    heap->data[index] = heap->data[smallest];
    heap->data[smallest] = temp;
    heapify_down(heap, smallest);
}

int heap_find(const MinHeap *heap, int x, int y) {
    int i;
    for (i = 0; i < heap->size; i++) {
        if (heap->data[i]->x == x && heap->data[i]->y == y) {
            return i;
        }
    }
    return -1;
}

void heap_decrease_key(MinHeap *heap, int index, int new_g, int new_h) {
    Node *node = heap->data[index];
    Node previous = *node;
    node->g = new_g;
    node->h = new_h;
    node->f = calc_f(new_g, new_h);
    // the "DecreaseKey" command can actually make the node worse,
    // so sift whichever direction it needs
    if (comes_before(node, &previous)) {
        heapify_up(heap, index);
    } else {
        heapify_down(heap, index);
    }
}

bool heap_is_empty(const MinHeap *heap) {
    return heap->size == 0;
}

void heap_free(MinHeap *heap) {
    int i;
    for (i = 0; i < heap->size; i++) {
        free(heap->data[i]);
    }
    free(heap->data);
    heap->data = NULL;
    heap->size = 0;
    heap->capacity = 0;
}

void closed_list_init(ClosedList *list) {
    list->capacity = INITIAL_CAPACITY;
    list->size = 0;
    list->data = malloc(list->capacity * sizeof *list->data);
}

void closed_list_add(ClosedList *list, Node *node) {
    if (list->size == list->capacity) {
        list->capacity = list->capacity * 2;
        list->data = realloc(list->data, list->capacity * sizeof(Node *));
    }
    list->data[list->size] = node;
    list->size++;
}

bool closed_list_contains(const ClosedList *list, int x, int y) {
    int i;
    for (i = list->size - 1; i >= 0; i--) {
        if (list->data[i]->x == x && list->data[i]->y == y) {
            return true;
        }
    }
    return false;
}

void closed_list_free(ClosedList *list) {
    int i;
    for (i = 0; i < list->size; i++) {
        free(list->data[i]);
    }
    free(list->data);
    list->data = NULL;
    list->size = 0;
    list->capacity = 0;
}

// read one full line, grow the buffer when it runs out of room
static int read_line(FILE *input, LineBuffer *line) {
    if (line->text == NULL) {
        line->capacity = 128;
        line->text = malloc(line->capacity);
    }
    size_t len = 0;
    int ch;
    while ((ch = getc(input)) != EOF && ch != '\n') {
        if (len + 1 >= line->capacity) {
            line->capacity *= 2;
            line->text = realloc(line->text, line->capacity);
        }
        line->text[len++] = (char)ch;
    }
    line->text[len] = '\0';
    return ch != EOF || len > 0;
}

static char *trim(char *text) {
    while (isspace((unsigned char)*text)) {
        text++;
    }
    size_t length = strlen(text);
    while (length > 0 && isspace((unsigned char)text[length - 1])) {
        text[--length] = '\0';
    }
    return text;
}

static char *next_content_line(FILE *input, LineBuffer *line) {
    while (read_line(input, line)) {
        char *text = trim(line->text);
        if (*text != '\0') {
            return text;
        }
    }
    return NULL;
}

// grab every number out of the line and stash it in values
static int parse_values(const char *text, long long *values, int max_values) {
    int count = 0;
    while (*text != '\0' && count < max_values) {
        bool is_number = isdigit((unsigned char)*text)
            || ((*text == '-' || *text == '+') && isdigit((unsigned char)text[1]));
        if (is_number) {
            char *end = NULL;
            values[count++] = clamp_to_int(strtoll(text, &end, 10));
            text = end;
        } else {
            text++;
        }
    }
    return count;
}

static void insert_milestone_node(const char *text, MinHeap *open_list) {
    long long values[MAX_LINE_VALUES];
    if (parse_values(text, values, MAX_LINE_VALUES) < 4) {
        fprintf(stderr, "warning: ignoring \"%s\"\n", text);
        return;
    }
    heap_insert(open_list, create_node((int)values[0], (int)values[1], (int)values[2], (int)values[3], NULL));
}

static bool is_list_target(char target) {
    return target == 'O' || target == 'C';
}

static void run_milestone_command(const char *command, MinHeap *open_list, ClosedList *closed_list) {
    char target = '\0';
    char action[32] = "";
    int consumed = 0;
    if (sscanf(command, " [ %c ] %31[A-Za-z]%n", &target, action, &consumed) != 2) {
        fprintf(stderr, "warning: ignoring \"%s\"\n", command);
        return;
    }
    target = (char)toupper((unsigned char)target);
    long long values[MAX_LINE_VALUES];
    int count = parse_values(command + consumed, values, MAX_LINE_VALUES);

    if (strcmp(action, "IsEmpty") == 0 && is_list_target(target)) {
        bool empty = target == 'O' ? heap_is_empty(open_list) : closed_list->size == 0;
        puts(empty ? "True" : "False");
    } else if (strcmp(action, "Find") == 0 && is_list_target(target) && count >= 2) {
        int x = (int)values[0];
        int y = (int)values[1];
        bool found = target == 'O' ? heap_find(open_list, x, y) != -1 : closed_list_contains(closed_list, x, y);
        printf("Node (%d, %d) has %s\n", x, y, found ? "been found" : "not been found");
    } else if (strcmp(action, "Extract") == 0 && target == 'O') {
        Node *node = heap_extract_min(open_list);
        if (node == NULL) {
            fputs("warning: the open list is empty\n", stderr);
            return;
        }
        closed_list_add(closed_list, node);
        printf("Extracted Node (%d, %d), f = %d, g = %d, h = %d\n", node->x, node->y, node->f, node->g, node->h);
    } else if (strcmp(action, "DecreaseKey") == 0 && target == 'O' && count >= 3) {
        int index = heap_find(open_list, (int)values[0], (int)values[1]);
        if (index == -1) {
            fprintf(stderr, "warning: node is not in the open list: \"%s\"\n", command);
            return;
        }
        Node *node = open_list->data[index];
        heap_decrease_key(open_list, index, (int)values[2], node->h);
        printf("Decreased key for Node (%d, %d): f = %d, g = %d, h = %d\n", node->x, node->y, node->f, node->g, node->h);
    } else {
        fprintf(stderr, "warning: ignoring \"%s\"\n", command);
    }
}

static int run_milestone(FILE *input, LineBuffer *line) {
    MinHeap open_list;
    ClosedList closed_list;
    heap_init(&open_list);
    closed_list_init(&closed_list);

    // everything before "done" / "Commands:" is a node to insert,
    // everything after is a command
    bool inserting = true;
    char *text;
    while ((text = next_content_line(input, line)) != NULL) {
        if (strcmp(text, "done") == 0 || strcmp(text, "Commands:") == 0) {
            inserting = false;
        } else if (inserting && text[0] != '[') {
            insert_milestone_node(text, &open_list);
        } else {
            inserting = false;
            run_milestone_command(text, &open_list, &closed_list);
        }
    }

    heap_free(&open_list);
    closed_list_free(&closed_list);
    return EXIT_SUCCESS;
}

static bool take_point(FILE *input, LineBuffer *line, char *text, long long *x, long long *y) {
    long long values[MAX_LINE_VALUES];
    for (; text != NULL; text = next_content_line(input, line)) {
        if (parse_values(text, values, MAX_LINE_VALUES) >= 2) {
            *x = values[0];
            *y = values[1];
            return true;
        }
    }
    return false;
}

static void add_wall(WallList *walls, Wall wall) {
    if (walls->count == walls->capacity) {
        walls->capacity = walls->capacity > 0 ? walls->capacity * 2 : INITIAL_CAPACITY;
        walls->items = realloc(walls->items, walls->capacity * sizeof *walls->items);
    }
    walls->items[walls->count++] = wall;
}

static void read_walls(FILE *input, LineBuffer *line, WallList *walls) {
    long long values[MAX_LINE_VALUES];
    char *text;
    while ((text = next_content_line(input, line)) != NULL && strcmp(text, "done") != 0) {
        int count = parse_values(text, values, MAX_LINE_VALUES);
        if (count >= 4) {
            Wall wall = {values[0], values[1], values[2], values[3]};
            add_wall(walls, wall);
            printf("(%lld, %lld), %lld, %lld\n", wall.x, wall.y, wall.width, wall.height);
        } else if (count > 0) {
            fprintf(stderr, "warning: ignoring \"%s\"\n", text);
        }
    }
}

// bounding box has to cover the start, the goal and every wall
static void init_grid(Grid *grid, long long start_x, long long start_y, long long goal_x, long long goal_y,
                      const WallList *walls) {
    grid->min_x = grid->max_x = start_x;
    grid->min_y = grid->max_y = start_y;

    if (goal_x < grid->min_x) grid->min_x = goal_x;
    if (goal_y < grid->min_y) grid->min_y = goal_y;
    if (goal_x > grid->max_x) grid->max_x = goal_x;
    if (goal_y > grid->max_y) grid->max_y = goal_y;

    size_t i;
    for (i = 0; i < walls->count; i++) {
        const Wall *wall = &walls->items[i];
        if (wall->width > 0 && wall->height > 0) {
            long long x2 = wall->x + wall->width - 1;
            long long y2 = wall->y + wall->height - 1;
            if (wall->x < grid->min_x) grid->min_x = wall->x;
            if (wall->y < grid->min_y) grid->min_y = wall->y;
            if (x2 > grid->max_x) grid->max_x = x2;
            if (y2 > grid->max_y) grid->max_y = y2;
        }
    }

    grid->width = grid->max_x - grid->min_x + 1;
    grid->height = grid->max_y - grid->min_y + 1;
    grid->walls = walls;
}

static bool in_bounds(const Grid *grid, long long x, long long y) {
    // wall corners can be bigger than INT_MAX, and casting that to int
    // wraps around to a negative number, so drop those cells
    return x >= grid->min_x && x <= grid->max_x && y >= grid->min_y && y <= grid->max_y
        && x <= INT_MAX && y <= INT_MAX;
}

static bool is_wall(const Grid *grid, long long x, long long y) {
    size_t i;
    for (i = 0; i < grid->walls->count; i++) {
        const Wall *wall = &grid->walls->items[i];
        if (x >= wall->x && x < wall->x + wall->width && y >= wall->y && y < wall->y + wall->height) {
            return true;
        }
    }
    return false;
}

// h_max = biggest Manhattan distance from any grid corner to the goal
static long long max_corner_distance(const Grid *grid, long long goal_x, long long goal_y) {
    long long best = 0;
    long long d = manhattan(grid->min_x, grid->min_y, goal_x, goal_y);
    if (d > best) best = d;
    d = manhattan(grid->min_x, grid->max_y, goal_x, goal_y);
    if (d > best) best = d;
    d = manhattan(grid->max_x, grid->min_y, goal_x, goal_y);
    if (d > best) best = d;
    d = manhattan(grid->max_x, grid->max_y, goal_x, goal_y);
    if (d > best) best = d;
    return best;
}

static int calc_h(int x, int y, int goal_x, int goal_y) {
    return clamp_to_int(manhattan(x, y, goal_x, goal_y));
}

static void expand_neighbours(const Grid *grid, Node *current, MinHeap *open_list, const ClosedList *closed_list,
                              int goal_x, int goal_y) {
    int i;
    for (i = 0; i < 4; i++) {
        long long next_x = (long long)current->x + dx[i];
        long long next_y = (long long)current->y + dy[i];
        if (!in_bounds(grid, next_x, next_y) || is_wall(grid, next_x, next_y)) {
            continue;
        }
        int x = (int)next_x;
        int y = (int)next_y;
        if (closed_list_contains(closed_list, x, y)) {
            continue;
        }
        int g = clamp_to_int((long long)current->g + 1);
        int index = heap_find(open_list, x, y);
        if (index == -1) {
            heap_insert(open_list, create_node(x, y, g, calc_h(x, y, goal_x, goal_y), current));
        } else if (g < open_list->data[index]->g) {
            Node *neighbour = open_list->data[index];
            neighbour->parent = current;
            heap_decrease_key(open_list, index, g, neighbour->h);
        }
    }
}

// the parent chain goes backwards, so fill an array and print it front to back
static void print_path(const Node *goal) {
    size_t length = 0;
    const Node *node;
    for (node = goal; node != NULL; node = node->parent) {
        length++;
    }
    const Node **path = malloc(length * sizeof *path);
    size_t position = length;
    for (node = goal; node != NULL; node = node->parent) {
        path[--position] = node;
    }
    size_t i;
    for (i = 0; i < length; i++) {
        printf("%s(%d, %d)", i == 0 ? "" : " ", path[i]->x, path[i]->y);
    }
    free(path);
}

static void run_astar(const Grid *grid, int start_x, int start_y, int goal_x, int goal_y) {
    MinHeap open_list;
    ClosedList closed_list;
    heap_init(&open_list);
    closed_list_init(&closed_list);
    heap_insert(&open_list, create_node(start_x, start_y, 0, calc_h(start_x, start_y, goal_x, goal_y), NULL));

    // pop the best node until we hit the goal or the open list runs dry
    for (;;) {
        Node *current = heap_extract_min(&open_list);
        closed_list_add(&closed_list, current);
        printf("(%d, %d)\n", current->x, current->y);
        if (current->x == goal_x && current->y == goal_y) {
            fputs("G\nPath:\n", stdout);
            print_path(current);
            break;
        }
        expand_neighbours(grid, current, &open_list, &closed_list, goal_x, goal_y);
        if (heap_is_empty(&open_list)) {
            fputs("F", stdout);
            break;
        }
        fputs("P\n", stdout);
    }

    heap_free(&open_list);
    closed_list_free(&closed_list);
}

static int run_search(FILE *input, LineBuffer *line, char *first_text, bool weighted) {
    long long start_x;
    long long start_y;
    long long goal_x;
    long long goal_y;
    if (!take_point(input, line, first_text, &start_x, &start_y)) {
        fputs("error: missing start coordinates\n", stderr);
        return EXIT_FAILURE;
    }
    printf("Start:\n(%lld, %lld)\n", start_x, start_y);
    if (!take_point(input, line, next_content_line(input, line), &goal_x, &goal_y)) {
        fputs("error: missing end coordinates\n", stderr);
        return EXIT_FAILURE;
    }
    printf("End:\n(%lld, %lld)\n", goal_x, goal_y);

    puts("Walls:");
    WallList walls = {NULL, 0, 0};
    read_walls(input, line, &walls);
    puts("done");

    Grid grid;
    init_grid(&grid, start_x, start_y, goal_x, goal_y, &walls);
    printf("SW Corner:\n(%lld, %lld), %lld, %lld\n",
           grid.min_x, grid.min_y, grid.width, grid.height);
    puts("Start Search:");

    weighted_costs = weighted;
    h_max = max_corner_distance(&grid, goal_x, goal_y);
    run_astar(&grid, (int)start_x, (int)start_y, (int)goal_x, (int)goal_y);
    weighted_costs = false;

    free(walls.items);
    return EXIT_SUCCESS;
}

int main(int argc, char *argv[]) {
    bool weighted = WEIGHTED_ASTAR != 0;
    int i;
    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--weighted") == 0 || strcmp(argv[i], "-w") == 0) {
            weighted = true;
        } else if (strcmp(argv[i], "--standard") == 0 || strcmp(argv[i], "-s") == 0) {
            weighted = false;
        } else {
            fprintf(stderr, "usage: %s [--weighted | --standard] < input\n", argv[0]);
            return EXIT_FAILURE;
        }
    }

    LineBuffer line = {NULL, 0};
    char *first_text = next_content_line(stdin, &line);
    int status;
    if (first_text == NULL) {
        fputs("error: no input\n", stderr);
        status = EXIT_FAILURE;
    } else if (first_text[0] == '[') {
        // milestone mode starts with a '[' on the very first line
        status = run_milestone(stdin, &line);
    } else {
        status = run_search(stdin, &line, first_text, weighted);
    }
    free(line.text);
    return status;
}
