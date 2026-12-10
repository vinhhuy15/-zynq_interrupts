# Zynq Interrupts

Lab 2 of my HW/SW co-design course: handling PL interrupts on the Zynq-7000 (ZedBoard, Vivado/Vitis 2025.2).

The push buttons sit on an AXI GPIO with its interrupt line routed to the PS through the GIC. Each press bumps a counter that is shown on the 8 LEDs (second AXI GPIO) and printed over UART.

## Layout

- `zynq_interrupts/`: Vivado project: block design and the exported `zynq_interrupt_system_wrapper.xsa`.
- `references/interrupt_counter_tut_2B.c`: button-interrupt counter (tutorial 2B). This is the version that matches the hardware in this repo.
- `interrupt_counter_update/`: Vitis app for tutorial 2D. It adds an AXI Timer interrupt, so the counter also goes up by one after every 3 timer interrupts.
- `docs/tutorial-2-interrupts.pdf`: lab handout.

Heads-up: the block design committed here only has the two GPIOs. To build `interrupt_counter_update`, first add an AXI Timer in Vivado and connect its interrupt to the concat block next to the GPIO interrupt, then re-export the XSA. To run the 2B code, the XSA as it is works.

## Build

1. Open `zynq_interrupts/zynq_interrupts.xpr`, generate the bitstream and export hardware (include bitstream).
2. In Vitis, create a platform from the XSA, then open `interrupt_counter_update` and point it at that platform. For the 2B version, create an empty app and add the file from `references/`.
3. Program the board and open a serial terminal at 115200 baud.

## License

MIT
