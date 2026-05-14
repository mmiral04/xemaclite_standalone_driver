#include <stdio.h>
#include <stdint.h>
#include <arpa/inet.h>

#include "xemaclite.h"
#include "xemaclite_status.h"
#include "ping_req_arguments.h"

/**************************** Constant definitions ***************************/
#define EMACLITE_BASEADDR 0x100000

/* 
 * Ping configuration and constants
 */
#define NUM_PING_REQ 12

#define NUM_OF_PING_REQ_PKTS	12	/* Number of ping req it generates */

#define ECHO_REPLY		        0x00	/* Echo reply */
#define HW_TYPE			        0x01	/* Hardware type (10/100 Mbps) */
#define ARP_REQUEST 		    0x01	/* ARP Request bits in Rx packet */
#define ARP_REPLY 		        0x02 	/* ARP status bits indicating reply */
#define IDEN_NUM		        0x02	/* ICMP identifier number */
#define IP_VERSION		        0x0604	/* IP version ipv4/ipv6 */
#define BROADCAST_ADDR 		    0xFFFF 	/* Broadcast Address */
#define CORRECT_CHECKSUM_VALUE	0xFFFF	/* Correct checksum value */
#define ARP_REQ_PKT_SIZE	    0x2A	/* ARP request packet size */
#define ICMP_PKT_SIZE 		    0x4A	/* ICMP packet length 74 Bytes 
                                           including Src and dest MAC Add */
#define IP_ADDR_SIZE		    4	    /* IP Address size in Bytes */
#define NUM_RX_PACK_CHECK_REQ	10	    /* Max num of Rx pack to be checked
					                       before sending another request */
#define NUM_PACK_CHECK_RX_PACK	100	    /* Max number of pack to be checked
					                       before to identify a Rx packet */
#define DELAY			        5000000 /* Used to introduce delay */

/*
 * IP configuration and constants
 */
#define SRC_MAC_ADDR_LOC	    3	/* Src MAC address location */
#define MAC_ADDR_LEN 		    3	/* MAC address length */
#define ETHER_PROTO_TYPE_LOC	6	/* Ethernet Proto type loc */

#define IP_ADDR_LEN 		    2	/* Size of IP address */
#define IP_START_LOC 		    7	/* IP header start location */
#define IP_HEADER_INFO_LEN	    7	/* IP header information length */
#define IP_HEADER_LEN 		    10 	/* IP header length */
#define IP_CHECKSUM_LOC		    12	/* IP header checksum location */
#define IP_REQ_SRC_IP_LOC 	    13	/* Src IP add loc of ICMP req */
#define IP_REQ_DEST_IP_LOC	    15	/* Dest IP add loc of ICMP req */

#define ICMP_KNOWN_DATA_LEN	    16	/* ICMP known data length */
#define ICMP_ECHO_FIELD_LOC 	17	/* Echo field loc */
#define ICMP_DATA_START_LOC 	17	/* Data field start location */
#define ICMP_DATA_LEN 		    18	/* ICMP data length */
#define ICMP_DATA_CHECKSUM_LOC	18	/* ICMP data checksum location */
#define ICMP_IDEN_FIELD_LOC	    19	/* Identifier field loc */
#define ICMP_DATA_LOC 		    19	/* ICMP data loc including
					                   identifier number and sequence number */
#define ICMP_SEQ_NO_LOC		    20	/* sequence number location */
#define ICMP_DATA_FIELD_LEN 	20 	/* Data field length */
#define ICMP_KNOWN_DATA_LOC	    21	/* ICMP known data start loc */

#define ARP_REQ_STATUS_LOC 	    10	/* ARP request loc */
#define ARP_REQ_SRC_IP_LOC 	    14	/* Src IP add loc of ARP req Packet */

/**************************** Function prototypes ****************************/
static int emaclitePingReqExample(uintptr_t deviceId);
static void sendArpReqFrame(XEmaclite *instancePtr);
static void sendEchoReqFrame(XEmaclite *instancePtr);
static int checkPacket(XEmaclite *instancePtr);
static int processRecvFrame(XEmaclite *instancePtr);
static int processArpFrame();
static int processIpFrame();
static uint16_t checkSumCalculation(uint16_t *rxFramePtr, int startLocation, int length);
static int compareData(uint16_t *lhsPtr, uint16_t *rhsPtr, int lhsLocation, int rhsLocation, int count);
static void setField(uint16_t *fieldBuffer, uint16_t *destPtr, int length);
static void setFieldHtons(uint16_t *fieldBuffer, uint16_t *destPtr, int length);

/*************************** Variable Definitions ****************************/
static uint8_t localMacAddr[MAC_ADDR_SIZE] = {
    0x00, 0x00, 0x5E, 0x00, 0xFA, 0x32              /* Local MAC address*/
};

static uint8_t localIpAddr[IP_ADDR_SIZE] = {
    192, 168, 1, 5                                  /* Local IP address */
};

static uint8_t destIpAddr[IP_ADDR_SIZE] = {
    192, 168, 1, 6                                  /* Destination IP address*/
};

static uint16_t destMacAddr[MAC_ADDR_SIZE];         /* Destination MAC address*/

static uint16_t broadcastMacAddr[MAC_ADDR_SIZE] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF              /* Broadcast MAC address */
};

static uint16_t emptyMacAddr[MAC_ADDR_SIZE] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00              /* Empty MAC address, used in ARP protocol */
};

static XEmaclite xemacliteInstance;

/* ICMP fixed data */
uint16_t IcmpData[ICMP_KNOWN_DATA_LEN] = {
	0x6162,	0x6364,	0x6566, 0x6768, 0x696A,	0x6B6C, 0x6D6E,	0x6F70,
	0x7172, 0x7374, 0x7576, 0x7761, 0x6263,	0x6465, 0x6667,	0x6869
};

/* IP header information */
uint16_t ipHeaderInfo[IP_HEADER_INFO_LEN] = {
    0x0800, /* ICMP type */
    0x4500, /* IPv4 type/length */
    0x003C, /* packet length */
    0x5566, /* identification */
    0x0000, /* fragment type */
    0x8001, /* TTL */
    0x0000, /* checksum */
};

/* RX and TX buffers */
static uint8_t rxFrame[XEL_MAX_FRAME_SIZE];
static uint8_t txFrame[XEL_MAX_FRAME_SIZE];

int seqNum; /* used to indicate the sequence number of the echo packet */

uint32_t recvFrameLength; /* used to indicate the length of the received frame */

int numOfPingReqPkts;     /* used to indicate the number of ping requests to be sent */

static int arpResolved = 0; /* flag to mark if the ARP protocol has been completed */

static struct argp argp = {options, parse_opt, 0, doc};

int main(int argc, char *argv[])
{
    arguments.debugMode = 0;
    argp_parse(&argp, argc, argv, 0, 0, &arguments);

    int status = emaclitePingReqExample(EMACLITE_BASEADDR);

    if (status != ST_SUCCESS) {
        printf("EmacLite ping request example failed\n");
        return ST_FAILURE;
    }

    printf("Successfully ran EmacLite ping request example\n");
    return ST_SUCCESS;
}

static int emaclitePingReqExample(uintptr_t baseAddr)
{
    int status, index, count, echoReplyStatus;
    XEmaclite *emacliteInstancePtr = &xemacliteInstance;
    seqNum = 0;
    recvFrameLength = 0;
    echoReplyStatus = ST_FAILURE;
    numOfPingReqPkts = NUM_OF_PING_REQ_PKTS;

    status = xemaclite_CfgDefault(emacliteInstancePtr, baseAddr);
    if (status != ST_SUCCESS)
      return ST_FAILURE;

    /* Set the MAC address */
    xemaclite_SetMacAddr(emacliteInstancePtr, localMacAddr);

    /* Empty receive buffer */
    xemaclite_FlushReceive(emacliteInstancePtr);

    while (numOfPingReqPkts--) {
        count = DELAY;
        while (count--) {}

        /* Send ARP or ICMP packet */
        if (!arpResolved) {
            sendArpReqFrame(emacliteInstancePtr);
        } else {
            sendEchoReqFrame(emacliteInstancePtr);
        }

        /* Check the next 10 packets for the response */
        index = NUM_RX_PACK_CHECK_REQ;
        while (index--) {
            echoReplyStatus = checkPacket(emacliteInstancePtr);
            if (echoReplyStatus == ST_SUCCESS) {
                break;
            }
        }

        /* If no echo reply is received, show error */
        if (echoReplyStatus == ST_FAILURE) {
            printf("Packet No: %d ", NUM_OF_PING_REQ_PKTS - numOfPingReqPkts);
            printf("Seq No %d Request timed out\n", seqNum);
        }

        /* Set up for next iteration */
        echoReplyStatus = ST_FAILURE;
    }
    return ST_SUCCESS;
}

static void sendArpReqFrame(XEmaclite *instancePtr)
{
    debug_printf("Sending ARP request...\n");

    uint16_t *tempPtr;
    uint16_t *txFramePtr;
    uint32_t nextTxBuffAddr;
    int i;

    txFramePtr = (uint16_t *) txFrame;

    nextTxBuffAddr = xemaclite_NextTransmitAddr(instancePtr);
    debug_printf("Next transmit address is 0x%x\n", nextTxBuffAddr);

    /* Add broadcast addres at the beginning of the TX buffer */
    setField((uint16_t *) broadcastMacAddr, txFramePtr, MAC_ADDR_LEN);
    txFramePtr += MAC_ADDR_LEN;

    /* Add local MAC address next */
    setField((uint16_t *) localMacAddr, txFramePtr, MAC_ADDR_LEN);
    txFramePtr += MAC_ADDR_LEN;

    *txFramePtr++ = htons(XEL_ETHER_PROTO_TYPE_ARP); /* Add Ethernet proto type */
    *txFramePtr++ = htons(HW_TYPE);                  /* Add Hardware type */
    *txFramePtr++ = htons(XEL_ETHER_PROTO_TYPE_IP);  /* Add IP proto type */
    *txFramePtr++ = htons(IP_VERSION);               /* Add IP version */
    *txFramePtr++ = htons(ARP_REQUEST);              /* Add ARP request bits */

    /*
     * ARP packet data
     */

    /* Add local MAC address */
    setField((uint16_t *) localMacAddr, txFramePtr, MAC_ADDR_LEN);
    txFramePtr += MAC_ADDR_LEN;

    /* Add local IP address */
    setField((uint16_t *) localIpAddr, txFramePtr, IP_ADDR_LEN);
    txFramePtr += IP_ADDR_LEN;


    /* Destination MAC address is empty */
    setField((uint16_t *) emptyMacAddr, txFramePtr, MAC_ADDR_LEN);
    txFramePtr += MAC_ADDR_LEN;

    /* Add destination IP address */
    setField((uint16_t *) destIpAddr, txFramePtr, IP_ADDR_LEN);
    txFramePtr += IP_ADDR_LEN;


    /* Transmit the frame */
    xemaclite_Send(instancePtr, (uint8_t *) &txFrame, ARP_REQ_PKT_SIZE);

    debug_printf("ARP request sent\n");
}

static void sendEchoReqFrame(XEmaclite *instancePtr)
{
    debug_printf("Sending Echo request frame...\n");

    uint16_t *tempPtr;
    uint16_t *txFramePtr;
    uint16_t *rxFramePtr;
    uint16_t checksum;
    uint32_t nextTxBuffBaseAddr;
    int i;

    txFramePtr = (uint16_t *) txFrame;
    rxFramePtr = (uint16_t *) rxFrame;

    nextTxBuffBaseAddr = xemaclite_NextTransmitAddr(instancePtr);
    debug_printf("Next transmit address is 0x%x\n", nextTxBuffBaseAddr);

    /* Add destination MAC address */
    setField((uint16_t *) destMacAddr, txFramePtr, MAC_ADDR_LEN);
    txFramePtr += MAC_ADDR_LEN;

    /* Add source MAC address */
    setField((uint16_t *) localMacAddr, txFramePtr, MAC_ADDR_LEN);
    txFramePtr += MAC_ADDR_LEN;

    /* Add IP header information */
    setFieldHtons((uint16_t *) ipHeaderInfo, txFramePtr, IP_START_LOC);
    txFramePtr += IP_START_LOC;

    /* Add source IP address */
    setField((uint16_t *) localIpAddr, txFramePtr, IP_ADDR_LEN);
    txFramePtr += IP_ADDR_LEN;

    /* Add destination IP address */
    setField((uint16_t *) destIpAddr, txFramePtr, IP_ADDR_LEN);
    txFramePtr += IP_ADDR_LEN;

    /* Add checksum */
    checksum = checkSumCalculation((uint16_t *) txFrame, IP_START_LOC, IP_HEADER_LEN);
    checksum = ~checksum;
    *((uint16_t *) txFrame + IP_CHECKSUM_LOC) = htons(checksum);

    /* Add echo field information */
    *txFramePtr++ = htons(XEL_ETHER_PROTO_TYPE_IP);

    /* Initialize checksum value to zeros */
    *txFramePtr++ = 0x0000;

    /* Add identifier and sequence number */
    *txFramePtr++ = htons(IDEN_NUM);
    *txFramePtr++ = htons((uint16_t) (++seqNum));

    /* Add known data to the frame */
    setField((uint16_t *) IcmpData, txFramePtr, ICMP_KNOWN_DATA_LEN);
    txFramePtr += ICMP_KNOWN_DATA_LEN;

    checksum = checkSumCalculation((uint16_t *) txFrame, ICMP_DATA_START_LOC, ICMP_DATA_FIELD_LEN);
    checksum = ~checksum;
    *((uint16_t *) txFrame + ICMP_DATA_CHECKSUM_LOC) = htons(checksum);

    /* Transmit the frame */
    xemaclite_Send(instancePtr, (uint8_t *) &txFrame, ICMP_PKT_SIZE);

    debug_printf("Echo request sent\n");
}

/* Receive the packet and process the frame.
 * Returns Success if an echo reply package is received or
 * ARP is resolved, Failure otherwise.
 */
static int checkPacket(XEmaclite *instancePtr) 
{
    int echoReplyStatus;
    int count = NUM_PACK_CHECK_RX_PACK;
    while (recvFrameLength == 0) {
        recvFrameLength = xemaclite_Recv(instancePtr, (uint8_t *) rxFrame);

        /* Avoid infinite while */
        if (count-- == 0)
            break;
    }

    /* Process the receive frame */
    if (recvFrameLength != 0) 
        echoReplyStatus = processRecvFrame(instancePtr);
    else
        debug_printf("No packet received\n");
        
    recvFrameLength = 0;
    return echoReplyStatus;
}

static int processRecvFrame(XEmaclite *instancePtr)
{
    debug_printf("Processing received packet...\n");

    uint16_t *rxFramePtr;
    uint16_t *tempPtr;
    uint16_t checksum;
    int i;
    int match = 0;
    int dataWrong = 0;

    rxFramePtr = (uint16_t *) rxFrame;
    tempPtr = (uint16_t *) localMacAddr;

    /* Compare MAC addresses */
    match = compareData(rxFramePtr, tempPtr, 0, 0, MAC_ADDR_LEN);
    if (match == ST_SUCCESS) {

        debug_printf("MAC address matches local MAC\n");

        if (ntohs(*(rxFramePtr + ETHER_PROTO_TYPE_LOC))  == XEL_ETHER_PROTO_TYPE_ARP) { /* Packet is ARP*/
            return processArpFrame();

        } else if (ntohs(*(rxFramePtr + ETHER_PROTO_TYPE_LOC)) == XEL_ETHER_PROTO_TYPE_IP) {/* Packet is IP */
            return processIpFrame();
        }

    } else
        debug_printf("MAC address does not match local MAC\n");

    return ST_FAILURE;
}

static int processArpFrame()
{
    debug_printf("Processing ARP packet...\n");

    uint16_t *rxFramePtr = (uint16_t *) rxFrame;
    uint16_t *tempPtr;
    int match, i;

    /* Check ARP packet type, ignore everything but replies */
    if (ntohs(*(rxFramePtr + ARP_REQ_STATUS_LOC)) == ARP_REPLY) {

        debug_printf("Packet is ARP reply\n");

        /* Compare destination IP with packet's source IP */
        tempPtr = (uint16_t *) destIpAddr;
        match = compareData(rxFramePtr, tempPtr, ARP_REQ_SRC_IP_LOC, 0, IP_ADDR_LEN);
        if (match == ST_SUCCESS) {

            debug_printf("ARP packet IP address matches local IP address\n");

            /* Save MAC address of the received packet to the destination MAC address buffer */
            i = MAC_ADDR_LEN;
            tempPtr = (uint16_t *) destMacAddr;
            while (i--) {
                *(tempPtr + i) = *(rxFramePtr + SRC_MAC_ADDR_LOC + i);
            }

            /* Mark ARP as completed */
            arpResolved = 1;

            debug_printf("ARP protocol is resolved, moving on to Echo requests\n");

            return ST_SUCCESS;

        } else {
            debug_printf("ARP packet IP address does not match local IP address\n");
        }
    }
    return ST_FAILURE;
}

static int processIpFrame()
{
    debug_printf("Processing IP packet...\n");

    uint16_t *rxFramePtr = (uint16_t *) rxFrame;
    uint16_t *tempPtr;
    int checksum, match;

    /* Calculate checksum */
    checksum = checkSumCalculation(rxFramePtr, ICMP_DATA_START_LOC, ICMP_DATA_FIELD_LEN);

    debug_printf("IP packet ICMP data:\n");
    debug_printf("\tChecksum: 0x%x\n", checksum);
    debug_printf("\tICMP echo field: 0x%x\n", *(rxFramePtr + ICMP_ECHO_FIELD_LOC));
    debug_printf("\tICMP iden field: 0x%x\n", *(rxFramePtr + ICMP_IDEN_FIELD_LOC));
    debug_printf("\tICMP seq num: 0x%x\n", *(rxFramePtr + ICMP_SEQ_NO_LOC));

    /* Verify packet */
    if ((checksum == CORRECT_CHECKSUM_VALUE) &&                       /* Verify checksum */
        (ntohs(*(rxFramePtr + ICMP_ECHO_FIELD_LOC)) == ECHO_REPLY) && /* Packet is echo reply */
        (ntohs(*(rxFramePtr + ICMP_IDEN_FIELD_LOC)) == IDEN_NUM) &&   /* Verify identifier number */
        (ntohs(*(rxFramePtr + ICMP_SEQ_NO_LOC)) == seqNum)) {          /* Verify sequence number */

        debug_printf("IP packet is correct\n");

        /* Compare received data with known data */
        tempPtr = IcmpData;
        match = compareData(rxFramePtr, tempPtr, ICMP_KNOWN_DATA_LOC, 0, ICMP_KNOWN_DATA_LEN);
        if (match == ST_FAILURE) {
            debug_printf("IP packet's ICMP known data does not match\n");
            return ST_FAILURE;

        } else {
            debug_printf("ICMP Echo reply packet received, %d remaining\n", numOfPingReqPkts);
            printf("Packet No: %d ", NUM_OF_PING_REQ_PKTS  - numOfPingReqPkts);
            printf("Seq No %d Echo Reply Packet received\n", seqNum);
            return ST_SUCCESS;
        }
    }
    return ST_FAILURE;
}

static uint16_t checkSumCalculation(uint16_t *rxFramePtr, int startLocation,
                                     int length)
{
    uint32_t sum = 0;
    uint16_t checksum = 0;
    int i;

    i = startLocation;
    while (i < (startLocation + length)) {
        sum = sum + htons(*(rxFramePtr + i));
        i++;
    }

    checksum = sum;
    sum = sum >> 16;
    checksum = sum + checksum;
    return checksum;
}

static int compareData(uint16_t *lhsPtr, uint16_t *rhsPtr, int lhsLocation,
                        int rhsLocation, int count)
{
    while (count--) {
        if (*(lhsPtr + lhsLocation + count) != *(rhsPtr + rhsLocation + count))
            return ST_FAILURE;
    }
    return ST_SUCCESS;
}


static void setField(uint16_t *fieldBuffer, uint16_t *destPtr, int length)
{
    int i = 0;
    while (i < length) {
        *destPtr++ = *(fieldBuffer + i);
        i++;
    }
}

static void setFieldHtons(uint16_t *fieldBuffer, uint16_t *destPtr, int length)
{
    int i = 0;
    while (i < length) {
        *destPtr++ = htons(*(fieldBuffer + i));
        i++;
    }
}