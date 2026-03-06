# DICOM Gateway Demo

This demo showcases the DICOM Gateway functionality using mock implementations for all external dependencies.

## Overview

The demo demonstrates:
- **DICOM Dataset Validation** - Using mock validation rules
- **Study Routing** - Mock routing decisions
- **Component Statistics** - Mock operation statistics
- **File Operations** - Mock DICOM file handling
- **Network Operations** - Mock PACS and Orthanc connections

## Building the Demo

```bash
# Build with debug preset
.\build.ps1 --setup --preset debug

# Or manual build
cmake --preset debug
cmake --build --preset debug
```

## Running the Demo

```bash
# Run the demo executable
.\out\build\debug\dicom_gateway_demo.exe
```

## Demo Features

### Mock Components

1. **MockDicomToolkitAdapter**
   - Returns predefined values for common DICOM tags
   - Mock file load/save operations
   - Used by validation rules for testing

2. **MockOrthancConnector**
   - Simulates successful Orthanc connections
   - Returns mock statistics
   - No actual HTTP requests made

3. **MockStudyRouter**
   - Accepts all studies for demo purposes
   - Returns mock routing decisions
   - Provides mock statistics

4. **MockDicomClient**
   - Simulates successful C-ECHO operations
   - Mock C-STORE operations
   - No actual network connections

5. **MockDicomServer**
   - Simulates server startup/shutdown
   - No actual DICOM server functionality

### Demo Scenarios

1. **Validation Demo**
   - Tests all validation rules
   - Shows pass/fail results
   - Demonstrates mock tag extraction

2. **Routing Demo**
   - Shows routing decision process
   - Displays routing statistics
   - Demonstrates decision logic

3. **Statistics Demo**
   - Component performance metrics
   - Success/failure rates
   - Operation counts

4. **File Operations Demo**
   - Mock DICOM file handling
   - Tag extraction examples
   - Storage operations

## Expected Output

```
========================================
  DICOM Gateway Demo with Mocks
========================================
This demo shows the gateway functionality
using mock implementations for all external
dependencies (Orthanc, PACS, file system).
========================================
=== Initializing DICOM Gateway Demo with Mocks ===
All mock components initialized successfully
=== Starting DICOM Gateway Demo ===
Mock: Testing Orthanc connection - SUCCESS
Mock: DICOM Server started on port 11112
Mock: C-ECHO to PACS - SUCCESS
=== Running Demo Scenarios ===
--- Demo: DICOM Dataset Validation ---
✓ Validation passed - all required tags present
Testing individual validation rules:
✓ RequiredTagsRule - PASSED
✓ ModalityRule - PASSED
✓ PatientIDRule - PASSED
✓ StudyDateRule - PASSED
--- Demo: Study Routing ---
✓ Routing decision: Mock routing - accept all studies
  Destination: mock_storage
  Decision kind: STORE_LOCAL
--- Demo: Component Statistics ---
Orthanc Connector Statistics:
  Requests sent: 10
  Successful: 8
  Failed: 2
  Success rate: 80.0%
Study Router Statistics:
  Studies evaluated: 5
  Accepted: 4
  Rejected: 1
  Acceptance rate: 80.0%
--- Demo: File Operations ---
✓ Mock loaded dataset from: demo_input.dcm
✓ Mock saved dataset to: demo_output.dcm
✓ Mock tag (0010,0010): Mock Patient^Name
✓ Mock C-STORE operation successful for: demo_input.dcm
=== Demo Complete ===
All mock components demonstrated successfully!
In a real deployment, these would connect to actual
Orthanc server, PACS systems, and file storage.
=== Shutting Down Demo ===
Mock: DICOM Server stopped
Demo shutdown complete
```

## Integration with Real Components

The demo is designed to be easily replaceable with real implementations:

1. Replace mock factories with real factories
2. Update configuration to point to actual services
3. Remove mock adapter setup
4. Test with real DICOM files and systems

## Use Cases

- **Development** - Test logic without external dependencies
- **CI/CD** - Automated testing without infrastructure
- **Demonstration** - Show functionality to stakeholders
- **Debugging** - Isolate issues in specific components
