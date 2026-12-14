#ifndef MINIDSL_REPORT_H
#define MINIDSL_REPORT_H

#include <stdio.h>

#include "grammar.h"
#include "parser.h"
#include "pif.h"

/* print(format_result(grammar, result)), streamed (the derivation of a long
   program is far too large to build in memory). With productions_only only
   the ACCEPTED / Productions lines or the REJECTED line are printed. */
void print_result(FILE *out, const Cfg *grammar, const ParseResult *result,
                  const PifTokens *tokens, int productions_only);

#endif
