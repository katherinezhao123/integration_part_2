#include "util/list.h"

void list_link_init(list_link_t *link, void *parent) {
    link->next = NULL;
    link->prev = NULL;
    link->parent = parent;
}

void list_init(list_t *l) {
    l->head = NULL;
    l->tail = NULL;
    l->size = 0;
}

void list_insert_front(list_t *l, list_link_t *link) {
    if (l->size == 0) {
        l->tail = link;
    } else {
        l->head->prev = link;
    }
    link->prev = NULL;
    link->next = l->head;
    l->head = link;
    l->size++;
}

void list_insert_back(list_t *l, list_link_t *link) {
    if (l->size == 0) {
        l->head = link;
    } else {
        l->tail->next = link;
    }
    link->next = NULL;
    link->prev = l->tail;
    l->tail = link;
    l->size++;
}

void list_insert(list_t *l, list_link_t *link) {
    list_insert_back(l, link);
}

list_link_t *list_remove_front(list_t *l) {
    if (l->size == 0) {
        return NULL;
    }
    list_link_t *ret = l->head;
    l->head = ret->next;
    if (l->head != NULL) {
        l->head->prev = NULL;
    } else {
        l->tail = NULL;
    }
    ret->next = NULL;
    ret->prev = NULL;
    l->size--;
    return ret;
}

list_link_t *list_remove_back(list_t *l) {
    if (l->size == 0) {
        return NULL;
    }
    list_link_t *ret = l->tail;
    l->tail = ret->prev;
    if (l->tail != NULL) {
        l->tail->next = NULL;
    } else {
        l->head = NULL;
    }
    ret->next = NULL;
    ret->prev = NULL;
    l->size--;
    return ret;
}

void list_remove_link(list_t *l, list_link_t *link) {
    for (list_link_t *element = l->head; element != NULL;
                                         element = element->next) {
        if (element == link) {
            // head and tail have NULL neighbours, so fix the list ends instead
            if (element->prev != NULL) {
                element->prev->next = element->next;
            } else {
                l->head = element->next;
            }
            if (element->next != NULL) {
                element->next->prev = element->prev;
            } else {
                l->tail = element->prev;
            }
            element->next = NULL;
            element->prev = NULL;
            l->size--;
            return;
        }
    }
}
