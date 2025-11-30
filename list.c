// list/list.c
// 
// Implementation for linked list of memory blocks.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "list.h"

list_t *list_alloc() { 
    list_t *list = (list_t *)malloc(sizeof(list_t));
    if (list == NULL) {
        fprintf(stderr, "Error: malloc failed for list\n");
        exit(1);
    }
    list->head = NULL;
    return list; 
}

node_t *node_alloc(block_t *blk) {   
    node_t *node = (node_t *)malloc(sizeof(node_t));
    if (node == NULL) {
        fprintf(stderr, "Error: malloc failed for node\n");
        exit(1);
    }
    node->next = NULL;
    node->blk  = blk;
    return node; 
}

void list_free(list_t *l){
    if (l == NULL) {
        return;
    }

    node_t *current = l->head;
    while (current != NULL) {
        node_t *next = current->next;
        if (current->blk != NULL) {
            free(current->blk);
        }
        free(current);
        current = next;
    }

    free(l);
}

void node_free(node_t *node){
    free(node);
}

void list_print(list_t *l) {
    node_t *current = l->head;
    block_t *b;
  
    if (current == NULL) {
        printf("list is empty\n");
    }
    while (current != NULL) {
        b = current->blk;
        printf("PID=%d START:%d END:%d", b->pid, b->start, b->end);
        current = current->next;
    }
}

int list_length(list_t *l) { 
    node_t *current = l->head;
    int i = 0;
    while (current != NULL) {
        i++;
        current = current->next;
    }
    return i; 
}

void list_add_to_back(list_t *l, block_t *blk){  
    node_t *newNode = node_alloc(blk);
    newNode->next = NULL;

    if (l->head == NULL) {
        l->head = newNode;
    } else {
        node_t *current = l->head;
        while (current->next != NULL) {
            current = current->next;
        }
        current->next = newNode;
    }
}

void list_add_to_front(list_t *l, block_t *blk){  
    node_t *newNode = node_alloc(blk);
    newNode->next = l->head;
    l->head = newNode;
}

void list_add_at_index(list_t *l, block_t *blk, int index){
    node_t *newNode = node_alloc(blk);

    // Insert at front if list is empty or index <= 0
    if (l->head == NULL || index <= 0) {
        newNode->next = l->head;
        l->head = newNode;
        return;
    }

    node_t *current = l->head;
    int i = 0;

    // Move to the node just before the desired index (or last node)
    while (current->next != NULL && i < index - 1) {
        current = current->next;
        i++;
    }

    newNode->next = current->next;
    current->next = newNode;
}

void list_add_ascending_by_address(list_t *l, block_t *newblk){
   /*
    * Insert newblk into list l in ascending order based on the START address.
    */

    node_t *newNode = node_alloc(newblk);

    // Empty list or new block comes before head
    if (l->head == NULL || newblk->start <= l->head->blk->start) {
        newNode->next = l->head;
        l->head = newNode;
        return;
    }

    node_t *current = l->head;

    // Find insertion point: first node whose start is greater than newblk->start
    while (current->next != NULL && current->next->blk->start <= newblk->start) {
        current = current->next;
    }

    newNode->next = current->next;
    current->next = newNode;
}

void list_add_ascending_by_blocksize(list_t *l, block_t *newblk){
   /*
    * Insert newblk into list l in ascending order based on blocksize.
    * blocksize = end - start + 1
    */

    node_t *newNode = node_alloc(newblk);
    int new_size = newblk->end - newblk->start + 1;

    // Empty list
    if (l->head == NULL) {
        l->head = newNode;
        return;
    }

    int head_size = l->head->blk->end - l->head->blk->start + 1;

    // New block smaller or equal to head -> insert at front
    if (new_size <= head_size) {
        newNode->next = l->head;
        l->head = newNode;
        return;
    }

    node_t *current = l->head;

    /*
     * Traverse while new_size is greater than current->next block size.
     * This keeps same-sized blocks in FIFO order (new ones after old).
     */
    while (current->next != NULL) {
        int curr_size = current->next->blk->end - current->next->blk->start + 1;
        if (new_size <= curr_size) {
            break;
        }
        current = current->next;
    }

    newNode->next = current->next;
    current->next = newNode;
}

void list_add_descending_by_blocksize(list_t *l, block_t *blk){
    /*
     * Insert blk into list l in descending order by block size.
     */
    node_t *current;
    node_t *prev;
    node_t *newNode = node_alloc(blk);
    int newblk_size = blk->end - blk->start + 1;
    int curblk_size;
  
    if (l->head == NULL) {
        l->head = newNode;
    } else {
        prev = current = l->head;
        curblk_size = current->blk->end - current->blk->start + 1;

        if (current->next == NULL) {  // only one node in list
            if (newblk_size >= curblk_size) {  // place in front of current node
                newNode->next = l->head;
                l->head = newNode;
            } else {   // place behind current node
                current->next = newNode;
                newNode->next = NULL;
            }
        } else {  // two or more nodes in list
            if (newblk_size >= curblk_size) {  // place in front of current node
                newNode->next = l->head;
                l->head = newNode;
            } else {
                while (current != NULL && newblk_size <= curblk_size) {
                    prev = current;
                    current = current->next;
                    if (current != NULL) {
                        curblk_size = current->blk->end - current->blk->start + 1;
                    }
                }
                prev->next = newNode;
                newNode->next = current;
            }
        }
    }
}

void list_coalese_nodes(list_t *l){ 
   /*
    * 1. Assuming you have a list of blocks sorted in ascending order by address.
    * 2. Traverse with prev/current pointers:
    *    - If prev->end + 1 == current->start, they are adjacent and should be merged.
    *    - Extend prev->end to current->end, remove current node.
    *    - Otherwise, advance both pointers.
    */

    if (l == NULL || l->head == NULL) {
        return;
    }

    node_t *prev = l->head;
    node_t *current = prev->next;

    while (current != NULL) {
        block_t *prev_blk = prev->blk;
        block_t *curr_blk = current->blk;

        // Check adjacency
        if (prev_blk->end + 1 == curr_blk->start) {
            // Merge current into prev
            prev_blk->end = curr_blk->end;

            // Remove current node
            prev->next = current->next;
            free(curr_blk);
            node_t *to_free = current;
            current = prev->next;
            node_free(to_free);
        } else {
            // Not adjacent, move forward
            prev = current;
            current = current->next;
        }
    }
}

block_t* list_remove_from_back(list_t *l){
    block_t *value = NULL;

    if (l == NULL || l->head == NULL) {
        return NULL;  // empty list
    }

    node_t *current = l->head;

    // Single-node list
    if (current->next == NULL) {
        value = current->blk;
        l->head = NULL;        // list is now empty
        node_free(current);    // free node, keep block_t for caller
        return value;
    }

    // Multi-node list: find second-to-last node
    while (current->next->next != NULL) {
        current = current->next;
    }

    node_t *last = current->next;
    value = last->blk;
    current->next = NULL;
    node_free(last);

    return value;
}

block_t* list_get_from_front(list_t *l) {
    block_t *value = NULL;
    if (l->head == NULL) {
        return value;
    } else {
        node_t *current = l->head;
        value = current->blk;
    }
    return value; 
}

block_t* list_remove_from_front(list_t *l) { 
    block_t *value = NULL;
    if (l->head == NULL) {
        return value;
    } else {
        node_t *current = l->head;
        value = current->blk;
        l->head = l->head->next;
        node_free(current);
    }
    return value; 
}

block_t* list_remove_at_index(list_t *l, int index) { 
    int i;
    block_t *value = NULL;
    bool found = false;
  
    if (l->head == NULL) {
        return value;
    } else if (index == 0) {
        return list_remove_from_front(l);
    } else if (index > 0) {
        node_t *current = l->head;
        node_t *prev = current;
    
        i = 0;
        while (current != NULL && !found) {
            if (i == index) {
                found = true;
            } else {
                prev = current;
                current = current->next;
                i++;
            }
        }
    
        if (found) {
            value = current->blk; 
            prev->next = current->next;
            node_free(current);
        }
    }
    return value; 
}

bool compareBlks(block_t* a, block_t *b) {
    if (a->pid == b->pid && a->start == b->start && a->end == b->end)
        return true;
    return false;
}

bool compareSize(int a, block_t *b) {  // greater or equal
    if (a <= (b->end - b->start) + 1)
        return true;
    return false;
}

bool comparePid(int a, block_t *b) {
    if (a == b->pid)
        return true;
    return false;
}

bool list_is_in(list_t *l, block_t* value) { 
    node_t *current = l->head;
    while (current != NULL) {
        if (compareBlks(value, current->blk)) {
            return true;
        }
        current = current->next;
    }
    return false; 
}

block_t* list_get_elem_at(list_t *l, int index) { 
    int i;
    block_t *value = NULL;
    if (l->head == NULL) {
        return value;
    } else if (index == 0) {
        return list_get_from_front(l);
    } else if (index > 0) {
        node_t *current = l->head;
        i = 0;
        while (current != NULL) {
            if (i == index)
                return current->blk;
            current = current->next;
            i++;
        }
    }
    return value; 
}

int list_get_index_of(list_t *l, block_t* value){
    int i = 0;
    node_t *current = l->head;
    if (l->head == NULL) {
        return -1;
    }
  
    while (current != NULL) {
        if (compareBlks(value, current->blk)) {
            return i;
        }
        current = current->next;
        i++;
    }
    return -1; 
}

/* Checks to see if block of Size or greater exists in the list. */
bool list_is_in_by_size(list_t *l, int Size){ 
    node_t *current = l->head;
    while (current != NULL) {
        if (compareSize(Size, current->blk)) {
            return true;
        }
        current = current->next;
    }
    return false; 
}

/* Checks to see if pid of block exists in the list. */
bool list_is_in_by_pid(list_t *l, int pid){ 
    node_t *current = l->head;
    while (current != NULL) {
        if (comparePid(pid, current->blk)) {
            return true;
        }
        current = current->next;
    }
    return false; 
}

/* Returns the index at which the given block of Size or greater appears. */
int list_get_index_of_by_Size(list_t *l, int Size){
    int i = 0;
    node_t *current = l->head;
    if (l->head == NULL) {
        return -1;
    }
  
    while (current != NULL) {
        if (compareSize(Size, current->blk)) {
            return i;
        }
        current = current->next;
        i++;
    }

    return -1; 
}
                   
/* Returns the index at which the pid appears. */
int list_get_index_of_by_Pid(list_t *l, int pid){
    int i = 0;
    node_t *current = l->head;
    if (l->head == NULL) {
        return -1;
    }
  
    while (current != NULL) {
        if (comparePid(pid, current->blk)) {
            return i;
        }
        current = current->next;
        i++;
    }

    return -1; 
}
