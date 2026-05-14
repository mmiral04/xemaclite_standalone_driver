#include <sys/mman.h>
#include <fcntl.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <err.h>

#include "xemaclite_status.h"
#include "ping_req_arguments.h"

/**************************** Global variables *******************************/

static uintptr_t currentMappedAddr = 0;
static void *mapBase = (void *) -1;

#define MAP_SIZE 4096UL        /* Map hole pages*/
#define MAP_MASK (MAP_SIZE -1) /* Used to align addresses to page size*/


/************************** Function definitions *****************************/

/*
 * Translate a Physical Address to a Virtual Address using mmap
 * to map /dev/mem and returning the address.
 * */
static void * translateAddr(uintptr_t addr)
{
    int fd;
    void *virtAddr;

    
    if (currentMappedAddr == 0 || addr < currentMappedAddr || 
        addr >= currentMappedAddr + MAP_SIZE) {
            
            /* Unmap the previous page */
            if (currentMappedAddr != 0)
                munmap(mapBase, MAP_SIZE);
            
            /* Align address to MAP_SIZE */
            currentMappedAddr = addr & ~MAP_MASK;
            
            fd = open("/dev/mem", O_RDWR | O_SYNC);
            if (fd == -1) {
                debug_printf("Could not open /dev/mem\n");
                return (void *) - 1;
            }
            
            mapBase = mmap(0, MAP_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, fd, currentMappedAddr);
            if (mapBase == (void *) -1){
                debug_printf("Could not map physical address\n");
                return (void *) - 1;
            }
            
            close(fd);
    }
        
    virtAddr = mapBase + (addr & MAP_MASK);
    debug_printf("Value at 0x%x is: 0x%x\n", addr, *(uint32_t *) virtAddr);
    return virtAddr;
}

/*
 * Perform an 8-bit read operation
 */
static __inline uint8_t read8(uintptr_t addr)
{
    void *virtAddr = translateAddr(addr);
    return *(volatile uint8_t *) virtAddr;
}

/*
 * Perform a 16-bit read operation
 */
static __inline uint16_t read16(uintptr_t addr)
{
    void *virtAddr = translateAddr(addr);
    return *(volatile uint16_t *) virtAddr;
}

/*
 * Perform a 32-bit read operation
 */
static __inline uint32_t read32(uintptr_t addr)
{
    void *virtAddr = translateAddr(addr);
    return *(volatile uint32_t *) virtAddr;
}

/*
 * Perform a 64-bit read operation
 */
static __inline uint64_t read64(uintptr_t addr)
{
    void *virtAddr = translateAddr(addr);
    return *(volatile uint64_t *) virtAddr;
}

/*
 * Perform an 8-bit write operation
 */
static __inline void write8(uintptr_t addr, uint8_t value)
{
    void *virtAddr = translateAddr(addr);
    *(volatile uint8_t *) virtAddr = value;
}

/*
 * Perform a 16-bit write operation
 */
static __inline void write16(uintptr_t addr, uint16_t value)
{
    void *virtAddr = translateAddr(addr);
    *(volatile uint16_t *) virtAddr = value;
}

/*
 * Perform a 32-bit write operation
 */
static __inline void write32(uintptr_t addr, uint32_t value)
{
    void *virtAddr = translateAddr(addr);
    *(volatile uint32_t *) virtAddr = value;
}

/*
 * Perform a 64-bit write operation
 */
static __inline void write64(uintptr_t addr, uint64_t value)
{
    void *virtAddr = translateAddr(addr);
    *(volatile uint64_t *) virtAddr = value;
}
