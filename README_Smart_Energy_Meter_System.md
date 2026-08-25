# Smart Energy Meter System

![Circuit Diagram](Circuit_Diagram/Circuit_Diagram.jpg)

## Overview

The **Smart Energy Meter System** is a smart electrical monitoring and
protection system designed to measure important electrical parameters,
monitor energy consumption in real time, provide safety protections, and
present data through a web-based dashboard.

The system combines embedded hardware, electrical sensing, real-time
data visualization, automatic protection features, a custom 3D
enclosure, and a dashboard designed for both web and mobile viewing.

## Key Features

-   Real-time measurement of **voltage**
-   Real-time measurement of **current**
-   **Power** measurement
-   **Power factor** measurement
-   **Frequency** measurement
-   **Leakage current detection**
-   Real-time graphs and monitoring
-   **Month-end electricity bill prediction**
-   High-voltage alert when the measured voltage exceeds the
    configured/rated level
-   **Over-temperature protection**
-   Automatic interruption of current flow when temperature reaches a
    defined safety threshold
-   Web-based monitoring dashboard
-   Mobile-layout support
-   Custom-designed 3D enclosure
-   Complete circuit diagram and Arduino source code

## System Monitoring

The system continuously monitors the electrical condition of the
connected load and provides real-time information such as:

  -----------------------------------------------------------------------
  Parameter                           Function
  ----------------------------------- -----------------------------------
  Voltage                             Monitors the supply voltage

  Current                             Measures load current

  Power                               Determines electrical power
                                      consumption

  Power Factor                        Monitors the power factor of the
                                      load

  Frequency                           Measures supply frequency

  Leakage Current                     Detects abnormal/leakage current

  Temperature                         Used for thermal protection

  Energy Consumption                  Used for consumption monitoring and
                                      bill prediction
  -----------------------------------------------------------------------

## Protection Features

### High-Voltage Protection

The system monitors the supply voltage and can generate an alert when
the measured voltage becomes significantly higher than the
configured/rated voltage.

This feature is intended to help identify potentially unsafe
over-voltage conditions.

### Thermal Protection

Temperature is monitored continuously. When the measured temperature
reaches the configured safety threshold, the protection system can
interrupt the current flow to the source/load to help prevent
overheating and possible damage.

### Leakage Current Detection

The system monitors for leakage current and can identify abnormal
current conditions. This feature provides an additional layer of
electrical safety monitoring.

## Energy and Bill Prediction

The system can use the measured energy consumption to provide an
estimate of the **month-end electricity bill**.

This allows users to monitor their consumption throughout the month and
understand the expected cost before the billing period ends.

## Real-Time Dashboard

The project uses **ThingsBoard** for the monitoring dashboard.

The dashboard provides real-time visualization of the measured
electrical parameters and supports a mobile-friendly layout.

![Web Dashboard](Web_Dashboard/Web_Dashboard.jpg)

### Dashboard Information

The dashboard can be used to monitor:

-   Voltage
-   Current
-   Power
-   Power factor
-   Frequency
-   Leakage current
-   Temperature
-   Energy consumption
-   Real-time graphs
-   Bill prediction information
-   Protection/alert conditions

## Circuit Diagram

The complete circuit diagram is available in:

`Circuit_Diagram/Circuit_Diagram.jpg`

![Circuit Diagram](Circuit_Diagram/Circuit_Diagram.jpg)

## 3D Model

A custom enclosure was designed for the Smart Energy Meter System.

The repository contains STEP files for the different enclosure
components:

-   `Extra_Figure.step`
-   `Full_Body.step`
-   `Inside_Portion.step`
-   `Slide.step`

The STEP files can be opened using compatible CAD software such as
Autodesk Fusion, SolidWorks, FreeCAD, or other STEP-compatible
applications.

## Software

The main embedded source code is:

`smart_Energy_Meter_System.ino`

The project can be developed and uploaded using the Arduino IDE or
another compatible development environment.

### Basic Setup

1.  Install the Arduino IDE.
2.  Install the required board package for the microcontroller used in
    the project.
3.  Install the libraries required by the source code.
4.  Open `smart_Energy_Meter_System.ino`.
5.  Select the correct development board and COM port.
6.  Configure the required hardware/network settings.
7.  Upload the program to the microcontroller.
8.  Connect the hardware according to the circuit diagram.
9.  Configure the ThingsBoard dashboard for data visualization.

## System Working Principle

The overall system operation can be represented as:

``` text
Electrical Supply / Load
          ↓
Electrical & Safety Sensors
          ↓
Measurement & Protection Circuit
          ↓
Microcontroller
          ↓
Data Processing
          ↓
ThingsBoard
          ↓
Web / Mobile Dashboard
          ↓
Real-Time Monitoring
```

At the same time, protection conditions are continuously evaluated:

``` text
Voltage Monitoring ──────→ High-Voltage Alert
Temperature Monitoring ──→ Thermal Protection
Leakage Monitoring ──────→ Leakage Detection
```

When a configured safety threshold is reached, the protection mechanism
can interrupt the current flow to protect the system and connected
equipment.

## Project Structure

``` text
smart-Energy-Meter-System/
│
├── 3D_Model/
│   ├── Extra_Figure.step
│   ├── Full_Body.step
│   ├── Inside_Portion.step
│   └── Slide.step
│
├── Circuit_Diagram/
│   └── Circuit_Diagram.jpg
│
├── Web_Dashboard/
│   └── Web_Dashboard.jpg
│
└── smart_Energy_Meter_System.ino
```

## Future Development

Possible future improvements include:

-   Development of a **dedicated mobile application**
-   Custom mobile and web interfaces instead of relying entirely on the
    existing dashboard platform
-   Cloud-based historical energy analytics
-   More advanced electricity-cost prediction
-   User notifications for abnormal electrical conditions
-   Extended data logging and historical reports
-   Improved protection and fault-detection algorithms
-   Remote control and configuration features

## Project Documentation

This repository contains:

-   Embedded system source code
-   Circuit diagram
-   3D enclosure models
-   Web dashboard reference
-   Project implementation files

Additional test results, photographs, calibration data, and technical
documentation can be added as the project develops.

## Author

**MD. Saif Al Islam Hemal**

Electrical & Electronics Engineering

## License

This project is provided for educational, research, and
project-development purposes.
