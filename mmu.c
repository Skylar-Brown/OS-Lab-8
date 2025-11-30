#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include "list.h"
#include "util.h"

void TOUPPER(char * arr){
    for (int i = 0; i < (int)strlen(arr); i++) {
        arr[i] = toupper((unsigned char)arr[i]);
    }
}

void get_input(char *args[], int input[][2], int *n, int *size, int *policy) 
{
    FILE *input_file = fopen(args[1], "r");
    if (!input_file) {
        fprintf(stderr, "Error: Invalid filepath\n");
        fflush(stdout);
        exit(0);
    }

    parse_file(input_file, input, n, size);
    fclose(input_file);
  
    TOUPPER(args[2]);
  
    if ((strcmp(args[2], "-F") == 0) || (strcmp(args[2], "-FIFO") == 0))
        *policy = 1;
    else if ((strcmp(args[2], "-B") == 0) || (strcmp(args[2], "-BESTFIT") == 0))
        *policy = 2;
    else if ((strcmp(args[2], "-W") == 0) || (strcmp(args[2], "-WORSTFIT") == 0))
        *policy = 3;
    else {
        printf("usage: ./mmu <input file> -{F | B | W }  \n(F=FIFO | B=BESTFIT | W-WORSTFIT)\n");
        exit(1);
    }
}

/**
 * Allocate memory for a process using the chosen policy.
 *
 * policy:
 *   1 -> FIFO / First Fit (unsorted by size, use list_add_to_back)
 *   2 -> Best Fit (ascending by block size)
 *   3 -> Worst Fit (descending by block size)
 */
void allocate_memory(list_t *freelist, list_t *alloclist, int pid, int blocksize, int policy) {
    /* 
     * blocksize - size of the block to allocate
     * pid       - process the block belongs to
     * alloclist - list of allocated memory blocks
     * freelist  - list of free memory blocks
     *
     * Steps:
     * 1. Check if a node is in FREE_LIST with blk(end - start + 1) >= blocksize.
     * 2. If so, remove it and continue; if not, print "Error: Not Enough Memory".
     * 3. Set blk->pid = pid.
     * 4. Set blk->end = blk->start + blocksize - 1.
     * 5. Add blk to ALLOC_LIST in ascending order by address.
     * 6. Handle the remaining memory (fragment), if any.
     */

    /* 1. Check if any block in free list can satisfy request */
    if (!list_is_in_by_size(freelist, blocksize)) {
        printf("Error: Not Enough Memory\n");
        return;
    }

    /* 2. Find first block with sufficient size and remove it */
    int idx = list_get_index_of_by_Size(freelist, blocksize);
    block_t *blk = list_remove_at_index(freelist, idx);
    if (blk == NULL) {
        printf("Error: Not Enough Memory\n");
        return;
    }

    int original_end = blk->end;
    int original_size = original_end - blk->start + 1;

    /* 3. Assign PID */
    blk->pid = pid;

    /* 4. Set new end based on requested blocksize */
    blk->end = blk->start + blocksize - 1;

    /* 5. Insert block into allocated list ordered by address */
    list_add_ascending_by_address(alloclist, blk);

    /* 6. Handle leftover fragment, if any */
    int leftover_size = original_size - blocksize;
    if (leftover_size > 0) {
        block_t *fragment = (block_t *)malloc(sizeof(block_t));
        if (fragment == NULL) {
            fprintf(stderr, "Error: malloc failed for fragment\n");
            exit(1);
        }

        fragment->pid   = 0;
        fragment->start = blk->end + 1;
        fragment->end   = original_end;

        if (policy == 1) {             // FIFO / First Fit
            list_add_to_back(freelist, fragment);
        } else if (policy == 2) {      // Best Fit
            list_add_ascending_by_blocksize(freelist, fragment);
        } else if (policy == 3) {      // Worst Fit
            list_add_descending_by_blocksize(freelist, fragment);
        }
    }
}

/**
 * Deallocate memory used by a process and return it to the free list.
 *
 * policy:
 *   1 -> FIFO / First Fit
 *   2 -> Best Fit
 *   3 -> Worst Fit
 */
void deallocate_memory(list_t *alloclist, list_t *freelist, int pid, int policy) { 
    /*
     * pid       - process id of the block to deallocate
     * alloclist - list of allocated memory blocks
     * freelist  - list of free memory blocks
     *
     * Steps:
     * 1. Check if a node is in ALLOC_LIST with blk->pid == pid.
     * 2. If so, remove it and continue; if not, print:
     *      "Error: Can't locate Memory Used by PID: <pid>"
     * 3. Set blk->pid back to 0.
     * 4. Insert blk back into FREE_LIST according to policy.
     */

    /* 1. Check that PID exists in allocated list */
    if (!list_is_in_by_pid(alloclist, pid)) {
        printf("Error: Can't locate Memory Used by PID: %d\n", pid);
        return;
    }

    /* 2. Remove the corresponding block from ALLOC_LIST */
    int idx = list_get_index_of_by_Pid(alloclist, pid);
    block_t *blk = list_remove_at_index(alloclist, idx);
    if (blk == NULL) {
        printf("Error: Can't locate Memory Used by PID: %d\n", pid);
        return;
    }

    /* 3. Mark as free */
    blk->pid = 0;

    /* 4. Insert into FREE_LIST using correct policy */
    if (policy == 1) {             // FIFO / First Fit
        list_add_to_back(freelist, blk);
    } else if (policy == 2) {      // Best Fit
        list_add_ascending_by_blocksize(freelist, blk);
    } else if (policy == 3) {      // Worst Fit
        list_add_descending_by_blocksize(freelist, blk);
    }
}

list_t* coalese_memory(list_t *list){
    list_t *temp_list = list_alloc();
    block_t *blk;
  
    // Sort the incoming list by address into temp_list
    while ((blk = list_remove_from_front(list)) != NULL) {
        list_add_ascending_by_address(temp_list, blk);
    }

    // The nodes/blocks are now in temp_list; we can free the old list struct
    free(list);

    // Merge adjacent blocks in-place in temp_list
    list_coalese_nodes(temp_list);
        
    return temp_list;
}

void print_list(list_t * list, char * message){
    node_t *current = list->head;
    block_t *blk;
    int i = 0;
  
    printf("%s:\n", message);
  
    while (current != NULL) {
        blk = current->blk;
        printf("Block %d:\t START: %d\t END: %d", i, blk->start, blk->end);
      
        if (blk->pid != 0)
            printf("\t PID: %d\n", blk->pid);
        else  
            printf("\n");
      
        current = current->next;
        i += 1;
    }
}

/* DO NOT MODIFY MAIN */
int main(int argc, char *argv[]) 
{
    int PARTITION_SIZE, inputdata[200][2], N = 0, Memory_Mgt_Policy;
  
    list_t *FREE_LIST = list_alloc();   // list that holds all free blocks (PID is always zero)
    list_t *ALLOC_LIST = list_alloc();  // list that holds all allocated blocks
    int i;
  
    if (argc != 3) {
        printf("usage: ./mmu <input file> -{F | B | W }  \n(F=FIFO | B=BESTFIT | W-WORSTFIT)\n");
        exit(1);
    }
  
    get_input(argv, inputdata, &N, &PARTITION_SIZE, &Memory_Mgt_Policy);
  
    // Allocate the initial partition of size PARTITION_SIZE
    block_t *partition = malloc(sizeof(block_t));   // create the partition meta data
    if (partition == NULL) {
        fprintf(stderr, "Error: malloc failed for initial partition\n");
        exit(1);
    }

    partition->start = 0;
    partition->end = PARTITION_SIZE + partition->start - 1;
                                   
    list_add_to_front(FREE_LIST, partition);          // add partition to free list
                                   
    for (i = 0; i < N; i++) { // loop through all the input data and simulate a memory management policy
        printf("************************\n");
        if (inputdata[i][0] != -99999 && inputdata[i][0] > 0) {
            printf("ALLOCATE: %d FROM PID: %d\n", inputdata[i][1], inputdata[i][0]);
            allocate_memory(FREE_LIST, ALLOC_LIST, inputdata[i][0], inputdata[i][1], Memory_Mgt_Policy);
        }
        else if (inputdata[i][0] != -99999 && inputdata[i][0] < 0) {
            printf("DEALLOCATE MEM: PID %d\n", abs(inputdata[i][0]));
            deallocate_memory(ALLOC_LIST, FREE_LIST, abs(inputdata[i][0]), Memory_Mgt_Policy);
        }
        else {
            printf("COALESCE/COMPACT\n");
            FREE_LIST = coalese_memory(FREE_LIST);
        }   
     
        printf("************************\n");
        print_list(FREE_LIST, "Free Memory");
        print_list(ALLOC_LIST,"\nAllocated Memory");
        printf("\n\n");
    }
  
    list_free(FREE_LIST);
    list_free(ALLOC_LIST);
  
    return 0;
}
