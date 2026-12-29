{
  description = "KPop — KDE Plasma 6 Wayland floating selection toolbar";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
  };

  outputs =
    { self, nixpkgs }:
    let
      system = "x86_64-linux";
      pkgs = import nixpkgs { inherit system; };
      cmakeLists = builtins.readFile ./CMakeLists.txt;
      versionMatch = builtins.match ".*project\\(kpop VERSION ([0-9.]+).*" cmakeLists;
      version =
        if versionMatch != null then
          builtins.head versionMatch
        else
          throw "Unable to parse project(kpop VERSION ...) from CMakeLists.txt";

      nativeDeps = [
        pkgs.cmake
        pkgs.ninja
        pkgs.pkg-config
        pkgs.kdePackages.extra-cmake-modules
        pkgs.kdePackages.wrapQtAppsHook
      ];

      buildDeps = [
        pkgs.kdePackages.qtbase
        pkgs.kdePackages.qtdeclarative
        pkgs.kdePackages.layer-shell-qt
        pkgs.kdePackages.kguiaddons
        pkgs.kdePackages.kglobalaccel
        pkgs.kdePackages.knotifications
        pkgs.kdePackages.kconfig
        pkgs.kdePackages.kstatusnotifieritem
        pkgs.kdePackages.kwindowsystem
        pkgs.kdePackages.kirigami
        pkgs.kdePackages.qqc2-desktop-style
        pkgs.libei
      ];
    in
    {
      packages.${system}.default = pkgs.stdenv.mkDerivation {
        pname = "kpop";
        inherit version;
        src = self;

        nativeBuildInputs = nativeDeps;
        buildInputs = buildDeps;

        cmakeBuildType = "Release";
        cmakeFlags = [
          "-DBUILD_TESTING=OFF"
        ];

        meta = with pkgs.lib; {
          description = "KDE Plasma 6 Wayland floating selection toolbar with libei paste-back";
          homepage = "https://github.com/jacostag/kpop";
          license = licenses.gpl3Plus;
          platforms = [ system ];
          mainProgram = "kpop";
        };
      };

      devShells.${system}.default = pkgs.mkShell {
        packages = nativeDeps ++ buildDeps;
      };
    };
}
