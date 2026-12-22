#ifndef LUMEL_CLI_H
#define LUMEL_CLI_H

#include <stddef.h>

/* Lint one .lml file. Returns 0 when there are no warnings, 1 on warnings
 * or error. Messages match the 1.4 linter. */
int cli_cmd_lint(const char* path);

/* Create a project from a template: kind is hello, cli, or app. Returns 0
 * on success, 1 on error. */
int cli_cmd_new(const char* kind, const char* name);

/* SHA-256 of a byte range as 64 lowercase hex characters plus NUL. */
void cli_sha256_hex(const void* data, size_t len, char out[65]);

#endif
