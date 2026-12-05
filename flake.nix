# aliou/keebs -- toolchain only. QMK itself is a local checkout in .qmk/
# managed by bin/keebs (see justfile and keebs.json).
{
  description = "aliou's QMK keyboards";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
  inputs.flake-utils.url = "github:numtide/flake-utils";

  outputs = { self, nixpkgs, flake-utils }:
    flake-utils.lib.eachDefaultSystem (system:
      let
        pkgs = import nixpkgs { inherit system; };
      in
      {
        devShells.default = pkgs.mkShell {
          packages = with pkgs; [
            qmk
            gcc-arm-embedded
            dfu-util
            wb32-dfu-updater
            gnumake
            git
            jq
            just
            python3
            nodejs
            pnpm
          ];

          shellHook = ''
            export QMK_HOME="$PWD/.qmk"
            export QMK_USERSPACE="$PWD"
          '';
        };
      });
}
