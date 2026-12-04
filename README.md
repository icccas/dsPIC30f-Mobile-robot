# dsPIC30F Mobile Robot
> **Course:** Applied Electronics (4th Year, BSc)  
> **Timeline:** Spring 2026  
> **Tools:** Altium Designer, MPLAB XC16 (C)

Custom PCB designed in **Altium Designer** and C firmware developed in **MPLAB XC16** for a Bluetooth-controlled mobile robot based on the **dsPIC30F4013** microcontroller.

## Hardware & PCB Design
* **Microcontroller:** dsPIC30F4013
* **Motor Driver:** L298N
* **Sensors & Communication:** HC-SR04 ultrasonic sensors, Bluetooth UART module
* **Manufacturing Note:** The PCB was intentionally designed as a **single-layer board** to accommodate in-house fabrication on a single-sided copper-clad laminate at the university laboratory. Routing, component placement, and jumper usage were optimized specifically for this manufacturing constraint rather than a standard multi-layer industrial stackup.

### Schematic
![Schematic](Hardware/schematic.png)

### PCB Layout
![PCB Layout](Hardware/pcb_layout.png)
