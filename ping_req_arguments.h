#pragma once
#include <stdlib.h>
#include <argp.h>

struct arguments {
    int debugMode ;
};

static struct arguments arguments;
static char doc[] = "XEmacLite manual Ping example";

static struct argp_option options[] = {
    {"debug", 'g', 0, 0, "Include debugging prints"},
    {0}
};

static error_t parse_opt(int key, char *arg, struct argp_state *state)
{
    struct arguments *args = state->input;
    switch (key)
    {
        case 'g': 
            args->debugMode = 1;
            break;
        default: return ARGP_ERR_UNKNOWN;
    }
    return 0;
}
#define debug_printf(...) if (arguments.debugMode) {printf(__VA_ARGS__);}