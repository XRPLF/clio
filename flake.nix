{
  description = "Nix related things for Clio";

  inputs = {
    # Clio is built with the same toolchain as xrpld, so its dev shells are reused as is.
    # Pin the latest xrpld commit that changed the dev shell: `flake.nix`, `flake.lock`,
    # `rust-toolchain.toml`, `nix/` or `conan/` (the shell installs its Conan profiles).
    # A matching `conan/` also stops profile reinstalls when switching to an xrpld checkout.
    # Its nixpkgs is deliberately not overridden with `follows`:
    # that would change the toolchain and lose the match with CI.
    xrpld.url = "github:XRPLF/rippled/3f571b94dbfa63c10ef3c5cfdfa310f33795c1ce";
  };

  outputs =
    { xrpld, ... }:
    {
      inherit (xrpld) devShells formatter;
    };
}
