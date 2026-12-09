# ResourceFlow
### C++17 Library Resource & Acquisition Management System

ResourceFlow is a C++17 library management and resource acquisition system designed to manage library resources, purchase operations, departmental budgets, spending quotas, and financial transactions.

The project demonstrates object-oriented programming principles, including inheritance, polymorphism, encapsulation, exception handling, and resource ownership.

## Technology Stack

- **Language:** C++17
- **Build System:** CMake
- **Testing:** Built-in test suite
- **Compiler:** GCC / Clang / MSVC

## Features

### 1. Resource Management
- Abstract `Resource` base class.
- Derived resource types: `Book`, `Journal`, `EBook`, `AudioBook`, and `Thesis`.
- Runtime polymorphism through virtual functions.
- Resource-specific categories and pricing.

### 2. Pricing and Discounts
- Hardcover book surcharge.
- Bulk discounts for print resources.
- Tiered pricing for electronic resources.
- Configurable tax policies for print and electronic resources.
- Pre-tax, tax, and post-tax cost calculations.

### 3. Budget and Quota Management
- Overall spending limits.
- Category-specific unit and spending quotas.
- Maximum distinct-title limits.
- Department-specific budgets and quotas.
- Year-end budget rollover.

### 4. Acquisition Management
- Purchase quotations and validation.
- Purchase approval and rejection.
- Batch purchase processing.
- Purchase history and reports.
- Order cancellation and refunds.
- Department-aware purchase operations.

### 5. Financial Accuracy
- `Money` class for monetary calculations.
- Integer-based minor-unit representation.
- Avoidance of floating-point rounding errors.
- Configurable tax calculations.

### 6. Testing and Demonstration
- Automated test executable.
- Demonstration program.
- Tests for resource management, pricing, quotas, taxes, cancellations, and departmental budgets.

## Project Structure

```text
ResourceFlow/
├── include/
│   └── bookmgmt/
├── src/
├── tests/
├── examples/
├── ANSWERS.md
├── CMakeLists.txt
└── README.md
```

## Build Instructions

### Prerequisites
- C++17-compatible compiler
- CMake 3.14 or newer

### Build

```bash
cmake -S . -B build
cmake --build build -j2
```

### Run Tests

```bash
ctest --test-dir build --output-on-failure
```

Alternatively:

```bash
./build/bookmgmt_tests
```

### Run Demonstration

```bash
./build/demo
```

## Design Principles

- Object-oriented design and abstraction.
- Inheritance and runtime polymorphism.
- Encapsulation of resource and financial operations.
- Exception-based error handling.
- Smart-pointer-based resource ownership.
- Modular separation of interfaces and implementations.
- Automated verification through tests.

## Documentation

`ANSWERS.md` contains the assignment implementation details, design decisions, and explanations of the implemented questions.

## Project Information

**Project:** ResourceFlow  
**Domain:** Library Management and Resource Acquisition  
**Language:** C++17  
**Build System:** CMake
