#include "util/string.h"

#include <stddef.h> // for NULL


long strlen(const char *str) {
    if (str == NULL) {
        return 0;
    }
    size_t length = 0;
    // loop until the end of the string
    while (str[length] != '\0') {
	    ++length;
    }
    return length;
}

char *strstr(const char *haystack, const char *needle) {
    if (haystack == NULL || needle == NULL) {
        return NULL;
    }
    size_t length_haystack = strlen(haystack);
    size_t length_needle = strlen(needle);

    for (size_t i = 0; i < length_haystack-length_needle + 1; ++i) {
        size_t needle_index = 0;
        size_t haystack_index = i;

        // If we find a potential match, walk through needle and haystack
        while (haystack[haystack_index] == needle[needle_index] && needle_index < length_needle) {
            ++needle_index;
            ++haystack_index;

        }

        // once we get to the end
        if (needle[needle_index] == '\0') {
            char *return_pointer = (char *)haystack;
            return (return_pointer + i);
        }
    }
    return NULL;
}


char *strncat(char *dest, const char *src, long n) {

    if (src == NULL || dest == NULL) {
        return dest;
    }
    
    size_t length_src = strlen(src);
    size_t length_dest = strlen(dest);

    // walk through src adding dest to it
    for (size_t i = 0; i <= length_src && i < n; ++i){
        dest[length_dest + i] = src[i];
    }
    return dest;
}

int strncmp(const char *s1, const char *s2, long n) {
    if (n < 0) {
        return 0;
    }

    if (s1 == NULL || s2 == NULL) {
        if (s1 == s2) {
            return 0;
        } else if (s1 == NULL) {
            return -1;
        } else {
            return 1;
        }
    }

    size_t s1_length = strlen(s1);
    size_t s2_length = strlen(s2);

    // walk down both strings and find the first mismatch
    for (size_t i = 0; i < s1_length && i < s2_length && i < n; ++i) {
        if (s1[i] > s2[i]) {
            return 1;
        } else if (s1[i] < s2[i]) {
            return -1;
        }
    }
    return 0;
}
