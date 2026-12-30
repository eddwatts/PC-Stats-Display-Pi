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
            header="class CKernel { CNetSubSystem m_Network; CScreenDevice m_Display; CTimer m_Timer; CScheduler m_Sched; };"
            code="""CKernel::CKernel (void): m_Network (IPAddress, NetMask, Gateway, DNS)
{}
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
            (sample/"Makefile").write_text("OBJS = main.o kernel.o")
            out=prepare.prepare(root)
            new=(out/"kernel.cpp").read_text()
            self.assertIn('m_Network(0, 0, 0, 0, "pcstats-pi")',new)
            self.assertIn("pcstats_pi::run(m_Network, m_Display, m_Timer, m_Sched);",new)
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
