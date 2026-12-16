"""Exercise the actual Android runtime import policy and copy path offline."""
import os
from pathlib import Path
import subprocess
import tempfile

android = Path(__file__).resolve().parents[1]
java = Path(os.environ["JAVA_HOME"]) / "bin"
activity = (android / "app/src/main/java/com/lovish/d2rmobile/DmActivity.java").read_text()
assert "RuntimeImport.needsImport(source, runtime, want, have, packaged)" in activity
assert "RuntimeImport.importPack(source, runtime" in activity
with tempfile.TemporaryDirectory(prefix="dm-runtime-import-") as out:
    subprocess.run([str(java / "javac"), "-d", out,
                    str(android / "app/src/main/java/com/lovish/d2rmobile/RuntimeImport.java"),
                    str(android / "tests/RuntimeImportTest.java")], check=True)
    subprocess.run([str(java / "java"), "-cp", out, "com.lovish.d2rmobile.RuntimeImportTest"], check=True)
