/*
 * mm-naive.c - The fastest, least memory-efficient malloc package.
 *
 * In this naive approach, a block is allocated by simply incrementing
 * the brk pointer.  A block is pure payload. There are no headers or
 * footers.  Blocks are never coalesced or reused. Realloc is
 * implemented directly using mm_malloc and mm_free.
 *
 * NOTE TO STUDENTS: Replace this header comment with your own header
 * comment that gives a high level description of your solution.
 */
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <unistd.h>
#include <string.h>

#include "mm.h"
#include "memlib.h"

/*********************************************************
 * NOTE TO STUDENTS: Before you do anything else, please
 * provide your team information in the following struct.
 ********************************************************/
team_t team = {
    /* Team name */
    "ateam",
    /* First member's full name */
    "Harry Bovik",
    /* First member's email address */
    "bovik@cs.cmu.edu",
    /* Second member's full name (leave blank if none) */
    "",
    /* Second member's email address (leave blank if none) */
    ""};

/* single word (4) or double word (8) alignment */
#define ALIGNMENT 8

/* rounds up to the nearest multiple of ALIGNMENT */
#define ALIGN(size) (((size) + (ALIGNMENT - 1)) & ~0x7)

#define SIZE_T_SIZE (ALIGN(sizeof(size_t)))

#define WSIZE 4
#define DSIZE 8
#define CHUNKSIZE (1<<12) // 등호 금지

#define MAX(x, y) ((x) > (y) ? (x): (y))

#define PACK(size, alloc) ((size) | (alloc))

#define GET(p) (*(unsigned int *)(p))
#define PUT(p, val) (*(unsigned int *)(p) = (val))

#define GET_SIZE(p) (GET(p) & ~0x7)
#define GET_ALLOC(p) (GET(p) & 0x1)

#define HDRP(bp) ((char *)(bp) - WSIZE) // 헤더 포인터를 반환
#define FTRP(bp) ((char *)(bp) + GET_SIZE(HDRP(bp)) - DSIZE)

#define PREV_PTR(bp) ((void **)(bp)) // 포인터의 포인터 타입, 일반적인 주소는 void * 타입
#define NEXT_PTR(bp) ((void **)(bp + DSIZE))

// PREV/NEXT 접근 매크로 정의
#define GET_PREV(bp) (*(PREV_PTR(bp)))
#define GET_NEXT(bp) (*(NEXT_PTR(bp)))

#define SET_PREV(bp, ptr) (*(PREV_PTR(bp)) = (ptr))
#define SET_NEXT(bp, ptr) (*(NEXT_PTR(bp)) = (ptr))

#define NEXT_BLKP(bp) ((char *)(bp) + GET_SIZE(((char *)(bp) - WSIZE))) // 블록 포인터(첫 번째 페이로드 바이트)를 반환
#define PREV_BLKP(bp) ((char *)(bp) - GET_SIZE(((char *)(bp) - DSIZE)))

static void *extend_heap(size_t words); 
static void *find_fit(size_t asize);    
static void place(void *bp, size_t asize); 
static void *coalesce(void *bp);       
static void insert_block(void *bp);
static void remove_block(void *bp);

static void *heap_listp;
static char *root; // 바이트 단위 연산을 위해서 char * 타입으로 선언하기


/*
 * mm_init - initialize the malloc package.
 */
int mm_init(void)
{

    if((heap_listp = mem_sbrk(4 * WSIZE)) == (void *) -1) {
        return -1;
    }

    PUT(heap_listp, 0); // padding
    PUT(heap_listp + (1*WSIZE), PACK(DSIZE, 1)); // Prologue Block Header
    PUT(heap_listp + (2*WSIZE), PACK(DSIZE, 1)); // Prologue BLock Footer
    PUT(heap_listp + (3*WSIZE), PACK(0, 1)); // Epilogue Block
    heap_listp += (2*WSIZE);
    root = NULL;

    if (extend_heap(CHUNKSIZE/WSIZE) == NULL) {
        return -1;
    }


    return 0;
}

static void *extend_heap(size_t words) {
    char *bp;
    size_t size;

    size = (words % 2) ? (words + 1) * WSIZE : words * WSIZE;
    if ((long)(bp = mem_sbrk(size)) == -1) {
        return NULL;
    }

    PUT(HDRP(bp), PACK(size, 0)); // Header
    PUT(FTRP(bp), PACK(size, 0)); // Footer
    PUT(HDRP(NEXT_BLKP(bp)), PACK(0, 1)); // Epilogue Block

    return coalesce(bp);
}

// 가용 리스트 관리 함수 구현 (LIFO)
static void insert_block(void *bp) {

    SET_NEXT(bp, root);

    if (root != NULL) {
        SET_PREV(root, bp);
    }

    SET_PREV(bp, NULL);

    root = bp;

}

static void remove_block(void *bp) {
    void *prev = GET_PREV(bp);
    void *next = GET_NEXT(bp);

    if (prev != NULL) {
        SET_NEXT(prev, next);
    } else {
        root = next;
    }

    if (next != NULL) {
        SET_PREV(next, prev);
    } 

    // next가 NULL이면
    // 아무것도 안해도 됨.

}

/*
 * mm_malloc - Allocate a block by incrementing the brk pointer.
 *     Always allocate a block whose size is a multiple of the alignment.
 */
void *mm_malloc(size_t size) {

    size_t asize;
    size_t extendsize;
    char *bp;

    if (size == 0) {
        return NULL;
    }

    if (size <= 2 * DSIZE) { // 16바이트 이하인지 체크
        asize = 3 * DSIZE; // 24바이트 필요

    } else {
        // N으로 나누기 직전에, N-1을 더해줌으로써 나머지가 1이라도 생기면 숫자를 다음 정수로 '밀어 올려' 버리는 것입니다.
        asize = DSIZE * ((size + (DSIZE) + (DSIZE - 1)) / DSIZE);
    }

    // 9.8 first fit 구현
    if ((bp = find_fit(asize)) != NULL) {
        place(bp, asize);
        return bp;
    }


    extendsize = MAX(asize, CHUNKSIZE);
    if ((bp = extend_heap(extendsize)) == NULL) {
        return NULL;
    }

    place(bp, asize);
    return bp;
}

static void *find_fit(size_t asize) {

    void *bp;

    for (bp = root;  bp != NULL; bp = GET_NEXT(bp)) { 
        if (asize <= GET_SIZE(HDRP(bp))) {
            return bp;
        }
    }

    return NULL;
}

static void place(void *bp, size_t asize) {
    
    size_t csize = GET_SIZE(HDRP(bp)); // 가용 블럭 전체 크기 저장

    remove_block(bp); // 할당했으니깐 가용 리스트에서 제거

    if ((csize - asize) >= (3 * DSIZE)) {
        PUT(HDRP(bp), PACK(asize, 1));
        PUT(FTRP(bp), PACK(asize, 1));


        void *next_bp = NEXT_BLKP(bp);
        PUT(HDRP(next_bp), PACK(csize - asize, 0));
        PUT(FTRP(next_bp), PACK(csize - asize, 0));

        insert_block(next_bp);


    } else {
        PUT(HDRP(bp), PACK(csize, 1));
        PUT(FTRP(bp), PACK(csize, 1));

    }
}

/*
 * mm_free - Freeing a block does nothing.
 */
void mm_free(void *bp) {

    size_t size = GET_SIZE(HDRP(bp));

    PUT(HDRP(bp), PACK(size, 0)); // 할당 상태 비트를 0으로 설정
    PUT(FTRP(bp), PACK(size, 0));    
    coalesce(bp);
}

static void *coalesce(void *bp) {
    
    size_t prev_alloc = GET_ALLOC(FTRP(PREV_BLKP(bp)));
    size_t next_alloc = GET_ALLOC(HDRP(NEXT_BLKP(bp)));
    size_t size = GET_SIZE(HDRP(bp));

    // CASE 1: prev, next 모두 할당됨.
    if (prev_alloc && next_alloc) {
        insert_block(bp); //
        return bp;
    
    // CASE 2: next만 할당됨.
    } else if (prev_alloc && !next_alloc) {

        remove_block(NEXT_BLKP(bp));

        size += GET_SIZE(HDRP(NEXT_BLKP(bp)));
        PUT(HDRP(bp), PACK(size, 0));
        PUT(FTRP(bp), PACK(size, 0)); // NEXT_BLKP(bp) X   

        insert_block(bp);

    // CASE 3: prev만 할당됨.
    } else if (!prev_alloc && next_alloc) {
       
        remove_block(PREV_BLKP(bp));

        size += GET_SIZE(HDRP(PREV_BLKP(bp)));
        PUT(FTRP(bp), PACK(size, 0));   
        PUT(HDRP(PREV_BLKP(bp)), PACK(size, 0));
        bp = PREV_BLKP(bp); 

        insert_block(bp);

    // CASE 4: 모두 가용 상태
    } else {

        remove_block(PREV_BLKP(bp));
        remove_block(NEXT_BLKP(bp));

        //size = 앞 + 현재 + 뒤
        size += GET_SIZE(HDRP(PREV_BLKP(bp))) + GET_SIZE(FTRP(NEXT_BLKP(bp)));
 
        PUT(HDRP(PREV_BLKP(bp)), PACK(size, 0));
        PUT(FTRP(NEXT_BLKP(bp)), PACK(size, 0));
        bp = PREV_BLKP(bp); 

        insert_block(bp);
    }

    return bp;

}

/*
 * mm_realloc - Implemented simply in terms of mm_malloc and mm_free
 */
void *mm_realloc(void *ptr, size_t size)
{

    void *oldptr = ptr;
    void *newptr;
    size_t copySize;

    newptr = mm_malloc(size);
    if (newptr == NULL)
        return NULL;
    copySize = *(size_t *)((char *)oldptr - SIZE_T_SIZE);
    if (size < copySize)
        copySize = size;
    memcpy(newptr, oldptr, copySize);
    mm_free(oldptr);
    return newptr;

}