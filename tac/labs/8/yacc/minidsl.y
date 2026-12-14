%{
/* Parser for the recipe Mini-DSL (bison, LALR(1)).
 * The 54 rules are the productions of grammars/minidsl_grammar.txt, in the same order, so a
 * rule's number is the production number. Each reduction builds a tree node; support.c
 * walks the tree in preorder, which gives the same string of productions as the LL(1)
 * parser of Lab 7 (leftmost derivation). */
#include <stddef.h>
#include "support.h"

/* every list in the grammar is right-recursive: the stack grows with the input */
#define YYMAXDEPTH 200000000
%}

%define api.value.type {int}

%token T_INPUT T_OUTPUT T_DEF T_BEGIN T_END T_IF T_THEN T_ELSE T_FOR T_IN T_PUT T_ON T_MINUTES
%token T_AND T_OR T_SET T_PAN T_POT T_OVEN T_TRAY T_LOW T_MEDIUM T_HIGH
%token T_IDENTIFIER T_NUMBER T_STRING
%token T_EQ T_NE T_GT T_LT T_GE T_LE T_ASSIGN T_COMMA

%start program

%%

program
    : statement_list                                             { $$ = node(1, 1, (int[]){$1}); }
    ;
statement_list
    : statement statement_list                                   { $$ = node(2, 2, (int[]){$1, $2}); }
    | %empty                                                     { $$ = node(3, 0, NULL); }
    ;
statement
    : input_st                                                   { $$ = node(4, 1, (int[]){$1}); }
    | output_st                                                  { $$ = node(5, 1, (int[]){$1}); }
    | for_loop_st                                                { $$ = node(6, 1, (int[]){$1}); }
    | if_st                                                      { $$ = node(7, 1, (int[]){$1}); }
    | def_st                                                     { $$ = node(8, 1, (int[]){$1}); }
    | cook_st                                                    { $$ = node(9, 1, (int[]){$1}); }
    | ass_st                                                     { $$ = node(10, 1, (int[]){$1}); }
    ;
input_st
    : T_INPUT ingredients                                        { $$ = node(11, 2, (int[]){$1, $2}); }
    ;
output_st
    : T_OUTPUT output_value                                      { $$ = node(12, 2, (int[]){$1, $2}); }
    ;
output_value
    : value                                                      { $$ = node(13, 1, (int[]){$1}); }
    | T_STRING                                                   { $$ = node(14, 1, (int[]){$1}); }
    ;
value
    : T_IDENTIFIER                                               { $$ = node(15, 1, (int[]){$1}); }
    | T_NUMBER                                                   { $$ = node(16, 1, (int[]){$1}); }
    ;
if_st
    : T_IF conditions T_THEN statement_list else_pt T_END        { $$ = node(17, 6, (int[]){$1, $2, $3, $4, $5, $6}); }
    ;
else_pt
    : T_ELSE statement_list                                      { $$ = node(18, 2, (int[]){$1, $2}); }
    | %empty                                                     { $$ = node(19, 0, NULL); }
    ;
conditions
    : condition conditions_rest                                  { $$ = node(20, 2, (int[]){$1, $2}); }
    ;
conditions_rest
    : logical conditions                                         { $$ = node(21, 2, (int[]){$1, $2}); }
    | %empty                                                     { $$ = node(22, 0, NULL); }
    ;
condition
    : value comparator value                                     { $$ = node(23, 3, (int[]){$1, $2, $3}); }
    ;
logical
    : T_AND                                                      { $$ = node(24, 1, (int[]){$1}); }
    | T_OR                                                       { $$ = node(25, 1, (int[]){$1}); }
    ;
comparator
    : T_EQ                                                       { $$ = node(26, 1, (int[]){$1}); }
    | T_NE                                                       { $$ = node(27, 1, (int[]){$1}); }
    | T_GT                                                       { $$ = node(28, 1, (int[]){$1}); }
    | T_LT                                                       { $$ = node(29, 1, (int[]){$1}); }
    | T_GE                                                       { $$ = node(30, 1, (int[]){$1}); }
    | T_LE                                                       { $$ = node(31, 1, (int[]){$1}); }
    ;
def_st
    : T_DEF T_IDENTIFIER T_BEGIN statement_list T_END            { $$ = node(32, 5, (int[]){$1, $2, $3, $4, $5}); }
    ;
for_loop_st
    : T_FOR T_IDENTIFIER T_IN T_IDENTIFIER statement_list T_END  { $$ = node(33, 6, (int[]){$1, $2, $3, $4, $5, $6}); }
    ;
cook_st
    : T_PUT put_value T_IN cookware T_ON heat_level T_FOR T_NUMBER T_MINUTES { $$ = node(34, 9, (int[]){$1, $2, $3, $4, $5, $6, $7, $8, $9}); }
    ;
cookware
    : T_PAN                                                      { $$ = node(35, 1, (int[]){$1}); }
    | T_POT                                                      { $$ = node(36, 1, (int[]){$1}); }
    | T_OVEN                                                     { $$ = node(37, 1, (int[]){$1}); }
    | T_TRAY                                                     { $$ = node(38, 1, (int[]){$1}); }
    ;
heat_level
    : T_LOW                                                      { $$ = node(39, 1, (int[]){$1}); }
    | T_MEDIUM                                                   { $$ = node(40, 1, (int[]){$1}); }
    | T_HIGH                                                     { $$ = node(41, 1, (int[]){$1}); }
    ;
put_value
    : ingredient                                                 { $$ = node(42, 1, (int[]){$1}); }
    ;
ass_st
    : T_SET T_IDENTIFIER T_ASSIGN assign_value                   { $$ = node(43, 4, (int[]){$1, $2, $3, $4}); }
    ;
assign_value
    : T_NUMBER                                                   { $$ = node(44, 1, (int[]){$1}); }
    | ingredients                                                { $$ = node(45, 1, (int[]){$1}); }
    ;
ingredients
    : ingredient ingredients_rest                                { $$ = node(46, 2, (int[]){$1, $2}); }
    ;
ingredients_rest
    : T_COMMA ingredients                                        { $$ = node(47, 2, (int[]){$1, $2}); }
    | %empty                                                     { $$ = node(48, 0, NULL); }
    ;
ingredient
    : words amount                                               { $$ = node(49, 2, (int[]){$1, $2}); }
    ;
amount
    : T_NUMBER                                                   { $$ = node(50, 1, (int[]){$1}); }
    | %empty                                                     { $$ = node(51, 0, NULL); }
    ;
words
    : T_IDENTIFIER words_rest                                    { $$ = node(52, 2, (int[]){$1, $2}); }
    ;
words_rest
    : T_IDENTIFIER words_rest                                    { $$ = node(53, 2, (int[]){$1, $2}); }
    | %empty                                                     { $$ = node(54, 0, NULL); }
    ;

%%
