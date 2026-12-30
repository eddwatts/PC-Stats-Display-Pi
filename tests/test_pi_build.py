import hashlib
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
from pi_lvgl_fixture import wrapper

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import build_pi as b


def sample(root):
    d = root / "sample" / "20-tcpsimple"
    d.mkdir(parents=True)
    (d / "kernel.h").write_text("""
class CKernel {
    CActLED m_ActLED;
    CInterruptSystem m_Interrupt;
    CScreenDevice m_Screen;
    CTimer m_Timer;
    CScheduler m_Scheduler;
    CNetSubSystem m_Net;
    CUSBHCIDevice m_USBHCI;
    CLogger m_Logger;
    CSerialDevice m_Serial;
};""")
    # Synthetic fixture with the actual Step51.1.1 initializer/conditional shape.
    (d / "kernel.cpp").write_text("""
#define USE_DHCP
CKernel::CKernel (void)
: m_Screen (m_Options.GetWidth (), m_Options.GetHeight ()),
  m_Timer (&m_Interrupt),
  m_USBHCI (&m_Interrupt, &m_Timer)
#ifndef USE_DHCP
  , m_Net (IPAddress, NetMask, DefaultGateway, DNSServer)
#endif
{}
boolean CKernel::Initialize (void)
{ return m_Net.Initialize (); }
TShutdownMode CKernel::Run (void)
{
    if (true) { test("}"); }
    return ShutdownHalt;
}
""")
    (d / "main.cpp").write_text("int main() {}")
    (d / "Makefile").write_text("OBJS=main.o kernel.o echoserver.o\nLIBS = circle.a")
    (d / "echoserver.h").write_text("// test fixture")
    (d / "echoserver.cpp").write_text("// test fixture")
    wrapper(root)
    return d


def fixtures(root):
    boot = root / "boot"
    boot.mkdir()
    (boot / "bootcode.bin").write_bytes(b"B" * 32768)
    (boot / "start.elf").write_bytes(b"\x7fELF" + b"x" * 300000)
    (boot / "fixup.dat").write_bytes(b"F" * 2048)
    (boot / "LICENCE.broadcom").write_bytes(b"Copyright test fixture " * 10)
    kernel = root / b.KERNEL
    kernel.write_bytes(b"K" * 8192)
    wlan=root/"wlan"
    wlan.mkdir()
    for name in b.WLAN_FILES:
        (wlan/name).write_bytes(b"W"*65536)
    return kernel, boot, wlan


class BuildTest(unittest.TestCase):
    def test_config(self):
        cfg, cmd = b.pi_config("1080p")
        self.assertIn("keymap=UK",cmd)
        self.assertIn("arm_64bit=0\n", cfg)
        self.assertIn("kernel=kernel8-32.img\n", cfg)
        self.assertIn("hdmi_group=1\nhdmi_mode=16\n", cfg)
        self.assertIn("framebuffer_width=1920\nframebuffer_height=1080\n", cfg)
        self.assertIn("width=1920 height=1080", cmd)
        self.assertEqual(len(cmd.strip().splitlines()), 1)
        self.assertNotIn("[pi4]", cfg)
        auto, auto_cmd = b.pi_config("Auto")
        self.assertNotIn("hdmi_mode", auto)
        self.assertNotIn("framebuffer_width", auto)
        self.assertNotIn("width=", auto_cmd)
        for profile,(w,h) in b.FRAMEBUFFERS.items():
            cfg,cmd=b.pi_config(profile)
            self.assertIn(f"framebuffer_width={w}\nframebuffer_height={h}",cfg)
            self.assertIn(f"width={w} height={h}",cmd)
            if profile not in ("1080p","720p"):
                self.assertNotIn("hdmi_force_hotplug",cfg)
        self.assertIn("hdmi_mode=4",b.pi_config("720p")[0])
        self.assertIn("display_default_lcd=1",b.pi_config("DSI")[0])
        with self.assertRaises(ValueError): b.pi_config("bad")

    def test_staging_complete_and_checksummed(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            kernel, boot, wlan = fixtures(root)
            dest = root / "results" / "build1"
            sd = b.stage_release(dest, kernel, boot, {"version": "test"}, "1080p", wlan)
            names = set(f.relative_to(sd).as_posix() for f in sd.rglob("*") if f.is_file())
            self.assertEqual(names, set(b.BOOT_NAMES) | {b.KERNEL,"config.txt","cmdline.txt"} | {"firmware/"+n for n in b.WLAN_FILES})
            manifest = json.loads((dest / "BUILD-INFO.json").read_text())
            self.assertEqual(manifest["video_mode"], "1080p")
            self.assertEqual(set(manifest["files"]), names)
            sums = (dest / "SHA256SUMS.txt").read_text()
            for name in names:
                content = (sd / name).read_bytes()
                digest = hashlib.sha256(content).hexdigest()
                self.assertEqual(manifest["files"][name], {"bytes":len(content),"sha256":digest})
                self.assertIn(f"{digest}  sdcard/{name}", sums)
            with self.assertRaises(RuntimeError):
                b.stage_release(dest, kernel, boot, {}, "1080p", wlan)

    def test_no_stage_on_missing_or_invalid_file(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            kernel, boot, wlan = fixtures(root)
            dest = root / "result"
            (boot / "start.elf").write_bytes(b"<html>" + b"x" * 300000)
            with self.assertRaises(RuntimeError): b.stage_release(dest,kernel,boot,{},"1080p",wlan)
            self.assertFalse(dest.exists())
            (boot / "start.elf").write_bytes(b"\x7fELF" + b"x" * 300000)
            (boot / "fixup.dat").unlink()
            with self.assertRaises(RuntimeError): b.stage_release(dest,kernel,boot,{},"1080p",wlan)
            self.assertFalse(dest.exists())

    def test_no_stage_on_missing_wlan_firmware(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp)
            kernel,boot,wlan=fixtures(root)
            (wlan/next(iter(b.WLAN_FILES))).unlink()
            dest=root/"release"
            with self.assertRaises(RuntimeError): b.stage_release(dest,kernel,boot,{},"1080p",wlan)
            self.assertFalse(dest.exists())

    def test_safe_repeat_generation(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            orig = sample(root)
            before = (orig / "kernel.cpp").read_bytes()
            app = b.regenerate_app(root)
            self.assertNotIn('m_Net', (app / "kernel.cpp").read_text())
            self.assertIn("pcstats_pi::run(m_Screen, m_Timer, m_Scheduler, m_USBHCI, m_Logger, m_Serial, m_PCStatsEMMC);", (app / "kernel.cpp").read_text())
            self.assertIn("return TRUE;", (app / "kernel.cpp").read_text())
            self.assertTrue((app / "echoserver.cpp").is_file())
            (app / "PCSTATS_GENERATED.txt").write_text(b.PREVIEW2_MARKER)
            (app / "stale.o").write_bytes(b"fake old object")
            self.assertEqual(b.regenerate_app(root),app)
            self.assertFalse((app / "stale.o").exists())
            self.assertEqual((orig / "kernel.cpp").read_bytes(),before)
            (app / "PCSTATS_GENERATED.txt").unlink()
            with self.assertRaises(RuntimeError): b.regenerate_app(root)
            self.assertTrue(app.is_dir())

    def test_lvgl_config(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp)
            addon=root/"addon"/"lvgl"
            addon.mkdir(parents=True)
            config=addon/"lv_conf.h"
            original="\n".join(f"#define LV_FONT_MONTSERRAT_{n} 0" for n in b.LVGL_FONTS)+"\n"
            config.write_text(original)
            digest=b.generate_lvgl_config(root)
            self.assertEqual(config.read_text(),original)
            result=addon/"pcstats_lv_conf.h"
            self.assertEqual(result.read_text(),original.replace(" 0"," 1"))
            self.assertEqual(b.sha256(result),digest)
            self.assertEqual(b.generate_lvgl_config(root),digest)
            config.write_text("")
            with self.assertRaises(RuntimeError): b.generate_lvgl_config(root)

    def test_lvgl_config_compiler_quoting(self):
        # Reproduce the LVGL #include exactly through GNU Make -> shell -> compiler.
        # Both C modules and the C++ Circle adapter must see the generated config.
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            addon = root / "addon" / "lvgl"
            addon.mkdir(parents=True)
            (addon / "lv_conf.h").write_text(
                "\n".join(f"#define LV_FONT_MONTSERRAT_{n} 0" for n in b.LVGL_FONTS) +
                "\n#define LV_USE_LOG 1\n")
            b.generate_lvgl_config(root)
            (root / "Config.mk").write_text(b.CONFIG_MK)
            source = "#include LV_CONF_PATH\n#if LV_FONT_MONTSERRAT_48 != 1 || LV_USE_LOG != 1\n#error wrong LVGL config\n#endif\n"
            (root / "probe.c").write_text(source)
            (root / "probe.cpp").write_text(source)
            (root / "Makefile").write_text(
                "include Config.mk\n.PHONY: all\nall:\n"
                "\t$(CC) $(DEFINE) -Iaddon -fsyntax-only probe.c\n"
                "\t$(CXX) $(DEFINE) -Iaddon -fsyntax-only probe.cpp\n")
            b.checked(["make", "-C", root], quiet=True)

    def test_command_errors_propagate(self):
        with self.assertRaisesRegex(RuntimeError, "exited 7"):
            b.checked([sys.executable,"-c","print('fake compile error'); raise SystemExit(7)"],quiet=True)

    def test_firmware_cache_detects_corruption(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            kernel, fixture, wlan = fixtures(root)
            calls=[]
            def fake_curl(cmd, **kwargs):
                self.assertEqual(cmd[0],"curl")
                output=Path(cmd[cmd.index("--output")+1])
                self.assertTrue(cmd[-1].startswith(b.FIRMWARE_URL))
                output.write_bytes((fixture / output.name).read_bytes())
                calls.append(output.name)
                return ""
            with patch.object(b,"checked",side_effect=fake_curl):
                cache=b.boot_firmware(root,None)
                self.assertEqual(len(calls),len(b.BOOT_NAMES))
                b.boot_firmware(root,None)
                self.assertEqual(len(calls),len(b.BOOT_NAMES))
                (cache / "fixup.dat").write_bytes(b"X" * 2048)
                b.boot_firmware(root,None)
                self.assertEqual(calls[-1],"fixup.dat")
                self.assertEqual(len(calls),len(b.BOOT_NAMES)+1)

    def test_full_driver_mocked_and_failed_build(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            circle = root / ".build" / "mock-circle"
            sample(circle)
            fake_kernel, boot, wlan = fixtures(root)
            (root / "tools").mkdir()
            (root / "core").mkdir()
            (root / "circle-app").mkdir()
            for f in ("tools/prepare_circle_app.py", "tools/build_pi.py", "circle-app/pcstats_pi.h"):
                (root/f).write_text("synthetic input")
            args=b.argparse.Namespace(check=False,clean=False,jobs=2,video_mode="1080p")
            true_compile=False
            def fake_check(cmd, **kw):
                if cmd[:2]==["bash","./makeall"] and cmd[-1].startswith("-j"):
                    for rel in b.LIBS:
                        lib=circle/rel
                        lib.parent.mkdir(parents=True,exist_ok=True)
                        lib.write_bytes(b"library")
                elif cmd[0]=="make" and Path(cmd[2])==circle/"addon/lvgl":
                    if cmd[-1]!="clean":
                        lib=circle/b.LVGL_LIBRARY
                        lib.parent.mkdir(parents=True,exist_ok=True)
                        lib.write_bytes(b"lvgl")
                elif cmd[0]=="make" and any(Path(cmd[2])==circle/folder for folder,_,_ in b.WLAN_LIBS):
                    if cmd[-1]!="clean":
                        for folder,name,_ in b.WLAN_LIBS:
                            if Path(cmd[2])==circle/folder:
                                lib=circle/folder/name
                                lib.parent.mkdir(parents=True,exist_ok=True)
                                lib.write_bytes(b"wlan library")
                elif cmd[0]=="make":
                    if not true_compile:
                        raise RuntimeError("synthetic compile failure")
                    app=Path(cmd[2])
                    (app/b.KERNEL).write_bytes(fake_kernel.read_bytes())
                elif cmd[0]=="cygpath":
                    return "C:/synthetic"
                return ""
            with patch.object(b,"ROOT",root), patch.object(b,"check_tools",return_value={"compiler":"mock","target":"arm-none-eabi","path":"mock"}), patch.object(b,"ensure_circle",return_value=(circle,"test-commit")), patch.object(b,"ensure_lvgl",return_value=("lvgl-pin","lvgl-config")), patch.object(b,"boot_firmware",return_value=boot), patch.object(b,"wlan_firmware",return_value=wlan), patch.object(b,"ensure_pinned_submodule",return_value="hostap-pin"), patch.object(b,"project_revision",return_value={"project_commit":"test","project_dirty":False}),patch.object(b,"checked",side_effect=fake_check):
                with self.assertRaisesRegex(RuntimeError,"synthetic compile failure"):
                    b.build(args)
                self.assertFalse((root/"build").exists())
                true_compile=True
                b.build(args)
                outputs=list((root/"build"/"pi3b-1080p").iterdir())
                self.assertEqual(len(outputs),1)
                self.assertTrue((outputs[0]/"sdcard"/b.KERNEL).is_file())
                self.assertTrue((outputs[0]/"build.log").is_file())

if __name__=="__main__":
    unittest.main()
