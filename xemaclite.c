#include <stdint.h>
#include <string.h>

#include "xemaclite.h"
#include "xemaclite_status.h"
#include "ping_req_arguments.h"

/*************************** Function prototypes *****************************/

static uint16_t xemaclite_GetReceiveDataLength(uintptr_t baseAddress);
void xemaclite_AlignedWrite(void *srcPtr, uintptr_t destPtr, unsigned byteCount);
void xemaclite_AlignedRead(uintptr_t srcPtr, void *destPtr, unsigned byteCount);
static int determineNextBuffer(XEmaclite *instancePtr);
static int calculateFrameLength(uintptr_t baseAddress);

/************************** Function definitions *****************************/

int xemaclite_CfgDefault(XEmaclite *instancePtr,
                         uintptr_t effectiveAddr)
{
    debug_printf("Configuring XEmaclite instance...\n");
    memset(instancePtr, 0, sizeof(XEmaclite));

    instancePtr->baseAddress = effectiveAddr;
    instancePtr->txPingPong = 1;
    instancePtr->rxPingPong = 1;
    instancePtr->mdioInclude = 0;
    instancePtr->loopback = 0;

    instancePtr->nextTxBufferToUse = 0x0;
    instancePtr->nextRxBufferToUse = 0x0;

    /* Clear TSR status register */
    xemaclite_WriteReg(instancePtr->baseAddress, XEL_TSR_OFFSET, 0);
    xemaclite_WriteReg(instancePtr->baseAddress, XEL_BUFFER_OFFSET + XEL_TSR_OFFSET, 0);

    instancePtr->isReady = 1;

    debug_printf("XEmaclite instance configured\n");
    return ST_SUCCESS;
}

void xemaclite_SetMacAddr(XEmaclite *instancePtr, uint8_t *addrPtr)
{
    debug_printf("Setting MAC address...\n");

    uintptr_t baseAddr;

    baseAddr = xemaclite_NextTransmitAddr(instancePtr);

    /* Copy MAC address to the transmit buffer */
    xemaclite_AlignedWrite(addrPtr, baseAddr, MAC_ADDR_SIZE);

    /* Set the length */
    xemaclite_WriteReg(baseAddr, XEL_TPLR_OFFSET, MAC_ADDR_SIZE);

    /* Update MAC address */
    xemaclite_SetTxStatus(baseAddr, XEL_TSR_PROG_MAC_ADDR);

    /* Wait for the MAC to finish the update */
    while ((xemaclite_GetTxStatus(baseAddr) & XEL_TSR_PROG_MAC_ADDR) != 0);

    debug_printf("MAC address set\n");
}

void xemaclite_AlignedWrite(void *srcPtr, uintptr_t destPtr, unsigned byteCount)
{
    unsigned i;
    unsigned length = byteCount;
    volatile uint32_t alignBuffer;
    volatile uint32_t *to32Ptr;
    uint32_t *from32Ptr;
    volatile uint16_t *to16Ptr;
    uint16_t *from16Ptr;
    volatile uint8_t *to8Ptr;
    uint8_t *from8Ptr;

    to32Ptr = (volatile uint32_t *)translateAddr(destPtr);

    if ((((uint32_t)srcPtr) & 0x00000003) == 0) {
        /* Buffer is world-aligned, no correction needed */

        from32Ptr = (uint32_t *)srcPtr;

        while (length > 3)
        {
            *to32Ptr++ = *from32Ptr++;
            length -= 4;
        }

        /* Remaining data is handled outside the if */
        alignBuffer = 0;
        to8Ptr = (uint8_t *)&alignBuffer;
        from8Ptr = (uint8_t *)from32Ptr;
    }
    else if ((((uint32_t)srcPtr) & 0x00000001) != 0) {
        /* Byte-aligned buffer, correction is needed */

        alignBuffer = 0;
        to8Ptr = (uint8_t *)&alignBuffer;
        from8Ptr = (uint8_t *)srcPtr;

        while (length > 3) {

            /* Copy bytes to temporary buffer */
            for (i = 0; i < 4; i++) {
                *to8Ptr++ = *from8Ptr++;
            }

            /* Output the buffer */
            *to32Ptr++ = alignBuffer;

            /* Reset temporary buffer and decrease length */
            to8Ptr = (uint8_t *)&alignBuffer;
            length -= 4;
        }

        /* Remaining data is handled outside the if */
        alignBuffer = 0;
        to8Ptr = (uint8_t *)&alignBuffer;
    }
    else {
        /* half-word-aligned buffer, correction is needed */

        alignBuffer = 0;
        to16Ptr = (uint16_t *)((void *)&alignBuffer);
        from16Ptr = (uint16_t *)srcPtr;

        while (length > 3) {

            /* copy half-words into the temporary buffer */
            for (i = 0; i < 2; i++) {
                *to16Ptr++ = *from16Ptr++;
            }

            /* Output the buffer */
            *to32Ptr++ = alignBuffer;

            /* Reset temporary buffer and decrease length */
            to16Ptr = (uint16_t *)((void *)&alignBuffer);
            length -= 4;
        }

        /* Remaining data is handled outside the if */
        alignBuffer = 0;
        to8Ptr = (uint8_t *)&alignBuffer;
        from8Ptr = (uint8_t *)from16Ptr;
    }

    /* Output the remaining data */
    for (i = 0; i < length; i++) {
        *to8Ptr++ = *from8Ptr++;
    }

    if (length) {
        *to32Ptr++ = alignBuffer;
    }
}

void xemaclite_AlignedRead(uintptr_t srcPtr, void *destPtr, unsigned byteCount)
{
    unsigned i;
    unsigned length = byteCount;
    volatile uint32_t alignBuffer;
    uint32_t *to32Ptr;
    volatile uint32_t *from32Ptr;
    uint16_t *to16Ptr;
    volatile uint16_t *from16Ptr;
    uint8_t *to8Ptr;
    volatile uint8_t *from8Ptr;

    from32Ptr = (uint32_t *)translateAddr(srcPtr);

    if ((((uint32_t)destPtr) * 0x00000003) == 0) {

        /* Word aligned buffer, no correction */
        to32Ptr = (uint32_t *)destPtr;

        while (length > 3) {
            *to32Ptr++ = *from32Ptr++;
            length -= 4;
        }

        /* Remaining data is handled outside if */
        to8Ptr = (uint8_t *)to32Ptr;
    }
    else if ((((uint32_t)destPtr) & 0x00000001) != 0) {

        /* Byte-aligned buffer, correction is needed */
        to8Ptr = (uint8_t *)destPtr;

        while (length > 3) {
            alignBuffer = *from32Ptr++;
            from8Ptr = (uint8_t *)&alignBuffer;

            for (i = 0; i < 4; i++) *to8Ptr++ = *from8Ptr++;

            length -= 4;
        }
    }
    else {
        /* Half-word-aligned buffer, correction is needed */
        to16Ptr = (uint16_t *)destPtr;

        while (length > 3) {
            alignBuffer = *from32Ptr++;
            from16Ptr = (uint16_t *)((void *)&alignBuffer);

            for (i = 0; i < 2; i++) *to16Ptr++ = *from16Ptr++;

            length -= 4;
        }

        /* Remaining data is handled outside if */
        to8Ptr = (uint8_t *)to16Ptr;
    }

    /* Read the remaining data */
    alignBuffer = *from32Ptr++;
    from8Ptr = (uint8_t *)&alignBuffer;

    for (i = 0; i < length; i++)
        *to8Ptr++ = *from8Ptr;
}

void xemaclite_FlushReceive(XEmaclite *instancePtr)
{
    debug_printf("Flushing receive buffers...\n");

    uint32_t reg;

    /* Preserve the IE bit */
    reg = xemaclite_GetRxStatus(instancePtr->baseAddress);
    reg &= XEL_RSR_RECV_IE_MASK;

    /* Write the value to flush the RX buffer */
    xemaclite_SetRxStatus(instancePtr->baseAddress, reg);

    /* Flush the pong buffer if available */
    if (instancePtr->rxPingPong != 0) {
        reg = xemaclite_GetRxStatus(instancePtr->baseAddress + XEL_BUFFER_OFFSET);
        reg &= XEL_RSR_RECV_IE_MASK;
        xemaclite_SetRxStatus(instancePtr->baseAddress + XEL_BUFFER_OFFSET, reg);
    }

    debug_printf("Receive buffers flushed\n");
}

int xemaclite_Send(XEmaclite *instancePtr, uint8_t *framePtr, unsigned byteCount)
{
    debug_printf("Sending frame...\n");

    uint32_t reg;
    uintptr_t nextBuffAddress;
    uintptr_t baseAddress;

    nextBuffAddress = xemaclite_NextTransmitAddr(instancePtr);
    debug_printf("Next TX buffer: 0x%x\n", nextBuffAddress);
    baseAddress = instancePtr->baseAddress;

    /* Truncate the length if it excedes the maximum packet size */
    if (byteCount > XEL_MAX_TX_FRAME_SIZE)
        byteCount = XEL_MAX_TX_FRAME_SIZE;

    /* Check if the buffer is available */
    reg = xemaclite_GetTxStatus(nextBuffAddress);
    if ((reg & (XEL_TSR_XMIT_BUSY_MASK | XEL_TSR_XMIT_ACTIVE_MASK)) == 0) {

        /* Buffer is available, update next buffer */
        if (instancePtr->txPingPong != 0)
            instancePtr->nextRxBufferToUse ^= XEL_BUFFER_OFFSET;

        /* Write the frame to the buffer */
        xemaclite_AlignedWrite(framePtr, nextBuffAddress, byteCount);

        /* Set buffer length in the status register */
        xemaclite_WriteReg(nextBuffAddress, XEL_TPLR_OFFSET,
                           (byteCount & (XEL_TPLR_LENGTH_MASK_HI | XEL_TPLR_LENGTH_MASK_LO)));

        /* Send the frame */
        reg = xemaclite_GetTxStatus(nextBuffAddress);
        reg |= XEL_TSR_XMIT_BUSY_MASK;
        xemaclite_SetTxStatus(nextBuffAddress, reg);

        debug_printf("Frame sent\n");
        return ST_SUCCESS;

    } else {
        debug_printf("Failed: Buffer 0x%x is not available\n", nextBuffAddress);
        return ST_FAILURE;
    }
}

uint16_t xemaclite_Recv(XEmaclite *instancePtr, uint8_t *FramePtr)
{
    debug_printf("Receiving packet...\n");

    uint16_t lengthType;
    uint16_t length;
    uint16_t reg;
    uintptr_t baseAddress;

    /* Determine the expected buffer and verify it has data */
    baseAddress = determineNextBuffer(instancePtr);
    if (baseAddress == ST_FAILURE) {
        debug_printf("No data was available to receive\n");
        return 0; /* No data was available */
    }

    /* Calculate the length based on the frame type */
    length = calculateFrameLength(baseAddress);
    
    /* Read from emaclite */
    xemaclite_AlignedRead((baseAddress + XEL_RXBUFF_OFFSET), FramePtr, length);
    
    /* Acknowledge the frame */
    reg = xemaclite_GetRxStatus(baseAddress);
    reg &= ~XEL_RSR_RECV_DONE_MASK;
    xemaclite_SetRxStatus(baseAddress, reg);
    
    debug_printf("Packet received\n");
    
    return length;
}

/* Return the next receive buffer with available data or ST_FAILURE
 * if no data is available
 */
static int determineNextBuffer(XEmaclite *instancePtr)
{
    uintptr_t baseAddress = xemaclite_NextReceiveAddr(instancePtr);
    uint32_t reg = xemaclite_GetRxStatus(baseAddress);

    if ((reg & XEL_RSR_RECV_DONE_MASK) == XEL_RSR_RECV_DONE_MASK) {

        debug_printf("Receive data in expected buffer\n");

        /* Update the next expected buffer */
        if (instancePtr->rxPingPong != 0)
            instancePtr->nextRxBufferToUse ^= XEL_BUFFER_OFFSET;
    }
    else {

        /* Try the other buffer */
        if (instancePtr->rxPingPong != 0)
            baseAddress ^= XEL_BUFFER_OFFSET;
        else
            return ST_FAILURE; /* If the PingPong buffer is not configured, no data was available */

        /* Verify it has data */
        reg = xemaclite_GetRxStatus(baseAddress);
        if ((reg & XEL_RSR_RECV_DONE_MASK) != XEL_RSR_RECV_DONE_MASK) {
            debug_printf("No data was available\n");
            return ST_FAILURE; /* No data was available*/
        }

        debug_printf("Receive data in next buffer\n");
    }
    return baseAddress;
}

static int calculateFrameLength(uintptr_t baseAddress)
{
    uint16_t lengthType, length;

    lengthType = xemaclite_GetReceiveDataLength(baseAddress);

    if (lengthType > XEL_MAX_FRAME_SIZE) {

        if (lengthType == XEL_ETHER_PROTO_TYPE_IP) { /* Packet is IP */
            length = ((xemaclite_ReadReg(baseAddress, XEL_HEADER_IP_LENGTH_OFFSET + XEL_RXBUFF_OFFSET) >> XEL_HEADER_SHIFT)
                      & (XEL_RPLR_LENGTH_MASK_HI | XEL_RPLR_LENGTH_MASK_LO));
            length += XEL_HEADER_SIZE + XEL_FCS_SIZE;

        }
        else if (lengthType == XEL_ETHER_PROTO_TYPE_ARP) { /* Packet is ARP */
            length = XEL_ARP_PACKET_SIZE + XEL_HEADER_SIZE + XEL_FCS_SIZE;

        }
        else {
            length = XEL_MAX_FRAME_SIZE;
        }
    }
    else {
        length = lengthType + XEL_HEADER_SIZE + XEL_FCS_SIZE;
    }

    return length;
}

static uint16_t xemaclite_GetReceiveDataLength(uintptr_t baseAddress)
{
    uint16_t length = ((xemaclite_ReadReg(baseAddress, XEL_HEADER_OFFSET + XEL_RXBUFF_OFFSET) >> XEL_HEADER_SHIFT)
                       & (XEL_RPLR_LENGTH_MASK_HI | XEL_RPLR_LENGTH_MASK_LO));
}