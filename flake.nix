{
  description = "DICOM viewer (ITK + VTK + Qt5, Wayland)";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
    flake-utils.url = "github:numtide/flake-utils";
  };

  outputs = { self, nixpkgs, flake-utils }:
    flake-utils.lib.eachDefaultSystem (system:
      let
        pkgs = nixpkgs.legacyPackages.${system};
      in {
        devShells.default = pkgs.mkShell {
          packages = with pkgs; [
            # Build tools
            cmake
            ninja
            pkg-config

            # Qt 5 (Wayland-native)
            qt5.qtbase
            qt5.qttools
            qt5.qtwayland

            # Imaging / visualization
            vtk
            itk
            gdcm

            # OpenMP (required by VTK)
            llvmPackages.openmp

            # Wayland runtime deps
            wayland
            wayland-protocols
            libxkbcommon
          ];

          shellHook = ''
            # DO NOT force xcb — let Qt auto-detect Wayland
            unset QT_QPA_PLATFORM
            unset QT_PLUGIN_PATH
            unset QT_QPA_PLATFORM_PLUGIN_PATH

            echo "Qt platform: Wayland (auto)"
          '';
        };
      });
}

