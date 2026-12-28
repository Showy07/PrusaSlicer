cmake_minimum_required(VERSION 3.20)
include(BundleUtilities)
fixup_bundle("${APP}" "" "${PREFIX}/lib;/opt/homebrew/lib")
verify_app("${APP}")
