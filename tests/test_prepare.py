import importlib.util
from pathlib import Path
import tempfile
import unittest
spec = importlib.util.spec_from_file_location("prepare", Path(__file__).parents[1]/"tools"/"prepare_circle_app.py")
prepare = importlib.util.module_from_spec(spec)
spec.loader.exec_module(prepare)

class PrepareTest(unittest.TestCase):
    def test_sample(self):
        with tempfile.TemporaryDirectory() as td:
            root=Path(td)
            sample=root/"sample"/"20-tcpsimple"
            sample.mkdir(parents=True)
            header="class CKernel { CActLED m_ActLED; CInterruptSystem m_Interrupt; CNetSubSystem m_Network; CScreenDevice m_Display; CTimer m_Timer; CScheduler m_Sched; CUSBHCIDevice m_USBHCI; CLogger m_Logger; CSerialDevice m_Serial; };"
            code="""CKernel::CKernel (void): m_USBHCI (&m_Interrupt, &m_Timer)
#ifndef USE_DHCP
    , m_Network (IPAddress, NetMask, Gateway, DNS)
#endif
{}
boolean CKernel::Initialize (void) { return m_Network.Initialize (); }
TShutdownMode CKernel::Run (void)
{
    // } The closing brace in a comment is not a function end.
    if (x) { test("}"); }
    return ShutdownHalt;
}
void Other() {}
"""
            (sample/"kernel.h").write_text(header)
            (sample/"kernel.cpp").write_text(code)
            (sample/"main.cpp").write_text("// mock scaffold")
            (sample/"Makefile").write_text("OBJS = main.o kernel.o\nLIBS = circle.a")
            out=prepare.prepare(root)
            new=(out/"kernel.cpp").read_text()
            self.assertNotIn('m_Network',new)
            self.assertIn('m_PCStatsEMMC(&m_Interrupt, &m_Timer, &m_ActLED)',new)
            self.assertIn("pcstats_pi::run(m_Display, m_Timer, m_Sched, m_USBHCI, m_Logger, m_Serial, m_PCStatsEMMC);",new)
            self.assertIn("m_USBHCI(&m_Interrupt, &m_Timer, TRUE)",new)
            self.assertIn("addon/lvgl/liblvgl.a", (out/"Makefile").read_text())
            self.assertTrue((out/"dashboard.h").is_file())
            self.assertNotIn("return ShutdownHalt",new)
            self.assertIn("void Other()",new)
            self.assertEqual((sample/"kernel.cpp").read_text(),code)
            self.assertTrue((out/"core"/"pi_model.h").exists())
            with self.assertRaises(ValueError): prepare.prepare(root)

    def test_fail_closed(self):
        with tempfile.TemporaryDirectory() as td:
            with self.assertRaises(ValueError): prepare.prepare(Path(td))
            self.assertFalse((Path(td)/"sample"/prepare.APP).exists())

if __name__ == "__main__":
    unittest.main()
