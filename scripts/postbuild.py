import glob, os, shutil, sys

out_dir = sys.argv[1]
qt_dir = os.path.join("third_party", "Qt6")

def copy_if_newer(src, dst_dir):
    os.makedirs(dst_dir, exist_ok=True)
    dst = os.path.join(dst_dir, os.path.basename(src))
    if not os.path.exists(dst) or os.path.getmtime(src) > os.path.getmtime(dst):
        shutil.copy2(src, dst)

def copy_from_package(package, dll_name, dst_dir):
    pattern = os.path.join("packages", package + ".*", "build", "native", "bin", "x64", dll_name)
    matches = sorted(glob.glob(pattern))
    if not matches:
        print("postbuild: " + dll_name + " not found in packages\\" + package)
        sys.exit(1)
    copy_if_newer(matches[-1], dst_dir)

for dll in glob.glob(os.path.join(qt_dir, "bin", "*.dll")):
    copy_if_newer(dll, out_dir)

for plugin_dir in ["platforms", "styles"]:
    for dll in glob.glob(os.path.join(qt_dir, "plugins", plugin_dir, "*.dll")):
        copy_if_newer(dll, os.path.join(out_dir, plugin_dir))

copy_from_package("Microsoft.Direct3D.DXC", "dxcompiler.dll", out_dir)
copy_from_package("Microsoft.Direct3D.DXC", "dxil.dll", out_dir)
copy_if_newer(os.path.join("src", "shaders", "ray_tracing_shaders.hlsl"), os.path.join(out_dir, "shaders"))
for scene in glob.glob(os.path.join("scenes", "*.crtscene")):
    copy_if_newer(scene, os.path.join(out_dir, "scenes"))