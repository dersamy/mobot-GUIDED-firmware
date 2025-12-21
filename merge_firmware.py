Import("env")

def merge_bin(source, target, env):
    import subprocess
    import os
    
    # Get build directory
    build_dir = env.subst("$BUILD_DIR")
    project_dir = env.subst("$PROJECT_DIR")
    
    bootloader = os.path.join(build_dir, "bootloader.bin")
    partitions = os.path.join(build_dir, "partitions.bin")
    firmware = os.path.join(build_dir, "firmware.bin")
    output = os.path.join(project_dir, "firmware_merged.bin")
    
    # Get esptool path from PlatformIO packages
    esptool_path = env.subst("$PYTHONEXE").replace("penv\\Scripts\\python.exe", "") + \
                   "packages\\tool-esptoolpy\\esptool.py"
    
    # Alternative: Use platform tools directly
    platform = env.PioPlatform()
    esptool_path = os.path.join(platform.get_package_dir("tool-esptoolpy"), "esptool.py")
    
    cmd = [
        env.subst("$PYTHONEXE"),
        esptool_path,
        "--chip", "esp32",
        "merge_bin", "-o", output,
        "--flash_mode", "dio",
        "--flash_freq", "40m",
        "--flash_size", "4MB",
        "0x1000", bootloader,
        "0x8000", partitions,
        "0x10000", firmware
    ]
    
    print("Creating merged firmware...")
    print(f"Using esptool: {esptool_path}")
    subprocess.run(cmd, check=True)
    print(f"Merged firmware created: {output}")

env.AddPostAction("$BUILD_DIR/firmware.bin", merge_bin)