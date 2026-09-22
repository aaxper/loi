{
    description = "Loi programming language";

    inputs = {
        nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
    };

    outputs = { self, nixpkgs, ... }:
        let
            supportedSystems = [ "x86_64-linux" "aarch64-linux" "x86_64-darwin" "aarch64-darwin" ];
            forAllSystems = nixpkgs.lib.genAttrs supportedSystems;
        in {
            packages = forAllSystems (system: {
                default =
                let
                    pkgs = nixpkgs.legacyPackages.${system};
                in
                    pkgs.stdenv.mkDerivation {
                        pname = "loi";
                        version = "0.0.1";
                        src = ./.;
                        buildInputs = with pkgs; [
                        ];
                        nativeBuildInputs = with pkgs; [
                            gnumake
                            gcc
                        ];
                    };
            });
            devShells = forAllSystems (system:
                let pkgs = nixpkgs.legacyPackages.${system}; in {
                    default = pkgs.mkShell {
                        name = "loi-dev";
                        nativeBuildInputs = with pkgs; [ gnumake gcc ];
                        shellHook = ''
                            export PATH="$PWD/bin:$PATH"
                        '';
                    };
                });

        };
}
