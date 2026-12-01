"""Conan hook, installed into the Conan home by `conan/init.sh`.

The xrpl recipe requires `xrpl-rpc-spec`, but no component of it uses that
dependency: only the `xrpld` executable links it, not `libxrpl`. Conan rejects
such a recipe when it's consumed, failing in xrpl's `package_info()` with:

    The direct dependency 'xrpl-rpc-spec' is not used by any
    '(cpp_info/components).requires'.

The hook makes the `libxrpl` component require `xrpl-rpc-spec`. Newer Conan
versions offer `cpp_info.ignored_requires` instead, but CI uses a Conan version
without it. This changes nothing for Clio: Clio links `rpcspec::rpcspec` itself,
and its graph has a single `xrpl-rpc-spec`.

TODO: Remove this hook once the xrpl recipe makes `xrpl-rpc-spec` a private
(`visible=False`) requirement.
"""

RPC_SPEC_REQUIRE = "xrpl-rpc-spec::xrpl-rpc-spec"


def post_package_info(conanfile):
    if conanfile.name != "xrpl":
        return
    libxrpl = conanfile.cpp_info.components["libxrpl"]
    if RPC_SPEC_REQUIRE not in libxrpl.requires:
        libxrpl.requires.append(RPC_SPEC_REQUIRE)
