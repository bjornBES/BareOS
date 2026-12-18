import os
import sys
import subprocess
import shutil

from config import arch, config, image_type

debug = False
if sys.argv.__len__() > 1:
    debug = True


project_root = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sys.path.append(project_root)

buildsPath = os.path.join(project_root, "build")
if not os.path.exists(buildsPath):
    print(f"{buildsPath} doesn't exist")
    exit(-1)

sys_root = os.path.join(project_root, f"rootfs/user")
sys_root_bin = os.path.join(sys_root, f"bin")
image = os.path.join(project_root, f"build/{arch}_{config}/image.iso")
kernel_elf = os.path.join(project_root, f"build/{arch}_{config}/kernel/kernel.elf")
stage2_elf = os.path.join(project_root, f"build/{arch}_{config}/stage2/stage2.elf")
init_elf = os.path.join(project_root, f"build/{arch}_{config}/user/init.elf")
libcore = os.path.join(project_root, f"build/{arch}_{config}/libcore.a")
libc = os.path.join(project_root, f"build/{arch}_{config}/user/libc.a")
ash = os.path.join(sys_root_bin, f"ash")

debug_bash_script = os.path.join(project_root, f"scripts/debug.sh")
run_bash_script = os.path.join(project_root, f"scripts/run.sh")
gdb_script = os.path.join(project_root, f".gdb_script.gdb")

if arch == "i686":
    qemu_command="qemu-system-i386"
else:
    qemu_command=f"qemu-system-{arch}"

qemu_args = [qemu_command]
active_cmd = ""

if arch == "i686":
    """"""
else:
    qemu_args.extend(["-global", "hpet.timers=4"])
    qemu_args.extend(["-global", "hpet.hpet-intcap=0x00fff004"])
    # qemu_args.extend(["-cpu", "core2duo-v1"])
    qemu_args.extend(["-cpu", "Icelake-Server-v7"])
    # qemu_args.extend(["-machine", "q35"])
    

if debug:
    active_cmd = debug_bash_script
    qemu_args.append("-S")
    qemu_args.extend(["-gdb", "tcp::1234"])

    
    gdb_args : list[str]

    gdb_args = ["gdb"]
    if os.path.exists(gdb_script):
        os.remove(gdb_script)
    with open(gdb_script, "x") as gdb_file:
        gdb_file.write( "target remote :1234\n" +
                    #    f"add-symbol-file {kernel_elf} 0xffffffff80000000\n" +
                       f"add-symbol-file {stage2_elf} 0x8000\n" +
                        "set disassembly-flavor intel\n"
                        )
        gdb_file.close()
    gdb_args.extend([kernel_elf, "-x", gdb_script])
    # print(gdb_args)
    
else:
    active_cmd = run_bash_script

qemu_args.extend(["-smp", "cores=2,threads=1,sockets=1"])
qemu_args.extend([
    "-k", "da", "-debugcon", "stdio", "-m", "64m", "-d", "guest_errors,strace,invalid_mem", "-D", "debug.txt",
    "-netdev", "user,id=mynet0", "-net", "nic,model=rtl8139,netdev=mynet0"])

if image_type == "floppy":
    qemu_args.append(f"-fda")
    qemu_args.append(f"{image}")
else:
    qemu_args.extend(["-drive", f"file={image},format=raw,id=disk,if=none"])
    qemu_args.extend(["-device", "ahci,id=ahci"])
    qemu_args.extend(["-device", "ide-hd,drive=disk"])
    
# qemu_args.extend(["-device", "vmware-svga"])
# qemu_args.extend(["-device", "isa-serial"])
# qemu_args.extend(["-device", "pci-serial"])
# qemu_args.extend(["-device", "virtio-serial-pci"])
qemu_args.extend(["-device", "e1000"])

qemu_args.extend(["-device", "sb16"])

qemu_args.extend(["-vga", "std"])

bash_args = ["bash", active_cmd, kernel_elf]
bash_args.extend(qemu_args)
# print(bash_args)

subprocess.run(bash_args)
