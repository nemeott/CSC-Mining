{
  description = "ns-3.25 + Aldalbahias/VLC module (vlcnew)";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-23.11";

    ns3-src = {
      url = "https://www.nsnam.org/releases/ns-allinone-3.25.tar.bz2";
      flake = false;
    };

    vlc-src = {
      url = "github:Aldalbahias/VLC";
      flake = false;
    };
  };

  outputs =
    {
      self,
      nixpkgs,
      ns3-src,
      vlc-src,
    }:
    let
      systems = [
        "x86_64-linux"
        "aarch64-linux"
      ];
      forAllSystems = f: nixpkgs.lib.genAttrs systems f;

      pkgsFor =
        system:
        import nixpkgs {
          inherit system;
          # python27 (and things it pulls in) are marked insecure/EOL.
          config.allowInsecurePredicate = _: true;
        };

      mkParts =
        system:
        let
          pkgs = pkgsFor system;
          python2 = pkgs.python27;
          stdenv = pkgs.gcc10Stdenv;

          buildDeps = [
            python2
            pkgs.pkg-config
            pkgs.sqlite
            pkgs.libxml2
            pkgs.bzip2
          ];

          # Flags approximating Ubuntu 16.04's GCC 5 behaviour.
          # cxxFlags = "-std=gnu++98 -fpermissive -Wno-deprecated-declarations";
          cxxFlags = "-O0 -g -std=gnu++98 -fpermissive -w";

          # Steps 3-5 of the Dockerfile: scaffold vlcnew, overlay the real
          # module source, copy the example scripts into scratch/.
          preparedSrc = pkgs.runCommand "ns3-vlc-src" { nativeBuildInputs = [ python2 ]; } ''
            mkdir -p $out
            cp -r ${ns3-src}/ns-3.25 $out/ns-3.25
            chmod -R u+w $out
            cd $out/ns-3.25

            # ns-3.25 predates -Wno-error configure switch; neutralise -Werror
            # so modern GCC warnings don't abort the build.
            sed -i "s/'-Werror'/'-Wno-error'/g" wscript

            cd src
            python2 ./create-module.py vlcnew
            rm -rf vlcnew/model/* vlcnew/helper/* vlcnew/examples/* \
                   vlcnew/test/* vlcnew/wscript

            cp -r ${vlc-src}/model/*    vlcnew/model/    2>/dev/null || true
            cp -r ${vlc-src}/helper/*   vlcnew/helper/   2>/dev/null || true
            cp -r ${vlc-src}/examples/* vlcnew/examples/ 2>/dev/null || true
            cp -r ${vlc-src}/test/*     vlcnew/test/     2>/dev/null || true
            cp    ${vlc-src}/wscript    vlcnew/wscript
            chmod -R u+w vlcnew

            cd ..
            # cp -r ${./examples}    scratch/

            substituteInPlace $(${pkgs.findutils} src/vlcnew scratch -type f \
              \( -name '*.cc' -o -name '*.h' -o -name '*.cpp' \)) \
              --replace 'vlc-channel-helper.h' 'vlcChannelHelper.h' \
              --replace 'vlc-device-helper.h' 'vlcDeviceHelper.h' \
              --replace 'vlc-net-device.h' 'vlcNetDevice.h' \
              --replace 'vlc-net-device-rx.h' 'vlcNetDeviceRX.h' \
              --replace 'vlc-net-device-tx.h' 'vlcNetDeviceTX.h' \
              --replace 'vlc-mobility-model.h' 'vlcMobilityModel.h' \
              --replace 'vlc-propagation-loss.h' 'VlcPropagationLoss.h' \
              --replace 'vlc-snr.h' 'VLC_SNR.h' \
              --replace 'vlc-error-model.h' 'VLC-error-model.h' \
              --replace 'vlc-channel.h' 'vlcchannel.h'
          '';
        in
        {
          inherit
            pkgs
            python2
            stdenv
            buildDeps
            cxxFlags
            preparedSrc
            ;
        };
    in
    {
      packages = forAllSystems (
        system:
        let
          p = mkParts system;
        in
        {
          # Prepared (patched + overlaid) source tree, not yet compiled.
          default = p.preparedSrc;
        }
      );

      # `nix flake check` / `nix build .#checks.<system>.build` does the full
      # configure + build inside the sandbox to prove the tree compiles.
      # (waf bakes absolute /build paths into RPATHs, so the result is not
      # installed; use the dev shell for actual work.)
      checks = forAllSystems (
        system:
        let
          p = mkParts system;
        in
        {
          build = p.stdenv.mkDerivation {
            name = "ns3-vlc-build-check";
            dontUnpack = true;
            nativeBuildInputs = p.buildDeps;
            CXXFLAGS = p.cxxFlags;
            buildPhase = ''
              cp -r ${p.preparedSrc}/ns-3.25 .
              chmod -R u+w ns-3.25
              cd ns-3.25
              patchShebangs waf
              python2 ./waf configure --disable-python --enable-examples --enable-tests
              python2 ./waf build -j$NIX_BUILD_CORES
            '';
            installPhase = "mkdir -p $out && echo ok > $out/result";
          };
        }
      );

      devShells = forAllSystems (
        system:
        let
          p = mkParts system;
        in
        {
          default = (p.pkgs.mkShell.override { inherit (p) stdenv; }) {
            packages = p.buildDeps ++ [
              p.pkgs.gdb
              p.pkgs.python27Packages.virtualenv
            ];
            CXXFLAGS = p.cxxFlags;
            hardeningDisable = [ "all" ];

            shellHook = ''
              if [ ! -d ns-3.25 ]; then
                echo ">> Copying prepared ns-3.25 + vlcnew tree to ./ns-3.25"
                cp -r ${p.preparedSrc}/ns-3.25 ./ns-3.25
                chmod -R u+w ns-3.25
                patchShebangs ns-3.25/waf
              fi

              # # Create and activate Python 2 virtualenv
              # if [ ! -d .venv ]; then
              #     echo ">> Creating Python 2 virtualenv"
              #     virtualenv -p ${p.python2}/bin/python2 .venv
              # fi
              # source .venv/bin/activate
                
              cd ns-3.25


              mkdir -p results
              mkdir -p log/RA
              cat <<'EOF'

              ns-3.25 + vlcnew ready. First time:
                ./waf configure --disable-python --enable-examples --enable-tests
                ./waf build
              Then:
                ./waf --run tcp-large-transfer

                # Claude-generated
                ./waf --run scratch/simple_vlc_link
                ./waf --run scratch/VPPMtest_reference
              EOF
            '';
          };
        }
      );
    };
}
