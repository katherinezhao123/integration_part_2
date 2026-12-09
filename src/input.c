#include "input.h"

#include "util/memset.h"
#include "util/string.h"

#include <stdlib.h> // for malloc, realloc, free only!

/*
 * TODO: implement me!
 *
 * Hint: what should the initial values of each of the attributes be input
 *       attributes be?
 */
void userinput_init() {
    memset(input_buffer, 0, BUFFER_SIZE);
    input_length = 0;
    num_tokens = 0;
    tokens = NULL;
}

/*
 * TODO: implement me!
 *
 * Hint: is there anything else that can be reused here?
 */
void userinput_reset() {
    free(tokens);
    userinput_init();

}

/*
 * TODO: implement me!
 * 
 * Hint: reset all values... anything that was dynamically allocated should be
 *       freed!
 */
void userinput_cleanup() {
    if (tokens == NULL){
        return;
    }
    free(tokens);

}

/*
 * TODO: implement me!
 *
 * Hints:
 *   - user input may be messy with its whitespace, be sure the command is not
 *   - command should end with '\0'
 *   - don't forget about the error cases! what behaviors should be undefined?
 */
long handle_user_input(const char *user_input, long strlen, char **command) {
    int is_space = 0;
    size_t last_space = 0;
    size_t first_non_space =0;
    size_t length_of_clean_string = 0;
    int ASCII_SPACE = 32;
    int ASCII_TAB = 9;
    int NEW_LINE = 10;
    int NULL_TERMINATOR = 0;
    if (user_input == NULL){
        *command = malloc(1);
        (*command)[0] = '\0';
        return 0;
    }
    //looks for the first non space and removes all leading whitespace 
    for (size_t i = 0; i < strlen; ++i) {
        if (user_input[i] != ASCII_SPACE && user_input[i] != ASCII_TAB) {
            first_non_space = i;
            break;
        }
    }
    *command = malloc(sizeof(char));
    //assigning to command 
    for (size_t i = first_non_space; i < strlen; ++i){
        char c = user_input[i];
        if (c == ASCII_SPACE || c == ASCII_TAB){
            if (!is_space && length_of_clean_string > 0){
                *command = realloc(*command, length_of_clean_string+1);
                (*command)[length_of_clean_string++] = ' ';
                is_space = 1;
            }
        } else if (c!=NEW_LINE && c != NULL_TERMINATOR){
            *command  = realloc(*command, length_of_clean_string +1);
            (*command)[length_of_clean_string ++] = c;
            is_space = 0;
        }
    }
    //remove final whitespace 
    if (length_of_clean_string > 0 &&
        (*command)[length_of_clean_string - 1] == ' ') {
        --length_of_clean_string;
    }

    *command = realloc(*command, length_of_clean_string + 1);
    (*command)[length_of_clean_string] = '\0';
    return length_of_clean_string;
}

/*
 * TODO: implement me!
 *
 * Hints:
 *   - we assume that str is a clean string... given this, what error cases
 *     might occur?
 *   - think about tokens' type... we have a pointer to an array of strings
 *     (which are themselves arrays...) how big is the array of strings?
 *      --> you may need to dynamically resize the array
 *      --> see "man 3 malloc" for further hints
 *   - be sure to modify the input string so that each token ends with a NULL
 *     character!
 */
long tokenize_input(char *str, long len, char ***tokens) {
    if (str ==  NULL){
        *tokens = malloc(sizeof(char *));
        (*tokens)[0] = NULL;
        return 0;
    }
    size_t capacity = 8;
    size_t count = 0;
    *tokens = malloc(capacity * sizeof(char *));
    if (len == 0) {
        (*tokens)[0] = NULL;
        return 0;
    }
    //assigns input to token array and resizes when capacity is hit including null terminator 
    char *start = str;
    for (long i = 0; i < len; ++i) {
        if (str[i] == ' ') {
            str[i] = '\0';
            if (count + 1 >= capacity) { //leaves room for the NULL terminator
                capacity *= 2;
                *tokens = realloc(*tokens, capacity * sizeof(char *));
            }
            (*tokens)[count++] = start;
            start = str + i + 1;
        }
    }

    if (count + 1 >= capacity) {
        capacity *= 2;
        *tokens = realloc(*tokens, capacity * sizeof(char *));
    }
    (*tokens)[count++] = start;
    (*tokens)[count] = NULL;

    return count;
}


