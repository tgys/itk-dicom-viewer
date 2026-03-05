# DICOM Volume Viewer

A 3D DICOM volume renderer using ITK, VTK, and Qt5.

## Features

- Load DICOM image series from a directory
- GPU-accelerated volume rendering with ray casting
- Interactive visualization controls (window/level, opacity, lighting)
- Export to STL using marching cubes

## Dependencies

- Qt5 (Widgets, Concurrent)
- VTK
- ITK with GDCM

## Building

```bash
# Using Nix (recommended)
nix develop
mkdir build && cd build
cmake .. -G Ninja
ninja

# Or with CMake directly
mkdir build && cd build
cmake ..
make
```

## Usage

```bash
./dicom_viewer
```

Select a directory containing DICOM files when prompted. The viewer will load the largest series found.

### Controls

- **Left-drag**: Rotate
- **Scroll**: Zoom
- **Middle-drag**: Pan
- **Sliders**: Adjust window center/width, flesh opacity, and lighting (specular, ambient, diffuse)
- **Export STL**: Save the volume as an STL mesh

## Screenshot

![DICOM Volume Viewer](https://s3.tesko.io/uploads/screenshot_2026-03-05-110331.png)
