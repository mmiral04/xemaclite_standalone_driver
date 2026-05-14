# Xemaclite standalone driver example

The code in this repository is a simplification of the code from the Xemaclite
standalone driver from 
([Embeddedsw](https://github.com/Xilinx/embeddedsw/tree/master/XilinxProcessorIPLib/drivers/emaclite/src)),
with most of the common dependencies for other drivers removed and modified to
work in systems with virtual memory, as opposed to the original driver that
only works with physical addresses.

# Virtual memory

To handle the usage of virtual memory, the I/O functions in `xemaclite_io.h`
were modified to perform a map of the file `/dev/mem` to a virtual address, and
use the returned address in the read and write operations.

# Usage

The driver works with the Ethernet MAC Lite IP core from Xilinx. The project has
been developed to be used as an example for the
[Core-V Wally](https://github.com/openhwgroup/cvw) project, more specifically,
as an example for the implementation of a MAC Ethernet controller, that can be
found in [this](https://github.com/mmiral04/cvw/tree/ethernet) fork. Therefore,
the physical address of the peripheral has been hard-coded to the address of the
MAC in the system.

The provided Makefile compiles the code with a RISC-V cross-compiler built with
the Buildroot system developed for the Wally project. The compiler can be
changed with the `CC` variable.

# Ping example

The file `ping_req_example.c` is an example implementation of the operation of
the ping command. The example performs the configuration of the MAC, makes ARP
requests to the destination device, and sends Ping requests if ARP was
successful.
