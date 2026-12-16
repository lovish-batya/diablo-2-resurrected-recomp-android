#!/usr/bin/env python3
"""Offline tests. No adb, installs, game inputs, or repository build outputs."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
import xml.etree.ElementTree as ET

ANDROID = Path(__file__).resolve().parents[1]
JAVA = ANDROID / "app/src/scaleProbe/java/com/lovish/d2rmobile"


def run(*cmd):
    subprocess.run([str(x) for x in cmd], check=True)


class ScaleLaunchTests(unittest.TestCase):
    def test_native(self):
        with tempfile.TemporaryDirectory(prefix="dm-scale-test-") as out:
            exe = Path(out) / "native"
            run("cc", "-std=c11", "-Wall", "-Wextra", "-Werror",
                "-DDM_ANDROID_DEBUG_ENV", "-DDM_TESTPROBE_LAUNCH",
                ANDROID / "tests/test_scale_launch.c", "-o", exe)
            run(exe)

    def test_compile_gates(self):
        with tempfile.TemporaryDirectory(prefix="dm-scale-gates-") as out:
            source = Path(out) / "gate.c"
            source.write_text('#include "scale_launch.h"\n'
                              '#if defined(DM_ANDROID_DEBUG_ENV) && defined(DM_TESTPROBE_LAUNCH)\n'
                              'int enabled_symbol(struct probe_state *s) { return probe_arm(s,"wrong",60,1,0); }\n'
                              '#else\nint disabled_symbol(void) { return 0; }\n#endif\n')
            for name, flags in [
                ("release", []), ("debug", ["-DDM_ANDROID_DEBUG_ENV"]),
                ("test_only", ["-DDM_TESTPROBE_LAUNCH"]),
                ("both", ["-DDM_ANDROID_DEBUG_ENV", "-DDM_TESTPROBE_LAUNCH"]),
            ]:
                obj = Path(out) / (name + ".o")
                run("cc", "-std=c11", "-D_POSIX_C_SOURCE=200809L",
                    "-I", ANDROID, *flags, "-c", source, "-o", obj)
                symbols = subprocess.check_output(["nm", str(obj)], text=True)
                self.assertEqual("enabled_symbol" in symbols, name == "both")

    def test_manifest_and_wiring(self):
        ns = "{http://schemas.android.com/apk/res/android}"
        manifest = ET.parse(ANDROID / "app/src/scaleProbe/AndroidManifest.xml")
        self.assertEqual(manifest.find("application").get(ns + "label"), "D2R Mobile (PoC)")
        tools = "{http://schemas.android.com/tools}"
        self.assertEqual(manifest.find("application").get(tools + "replace"), "android:label")
        main_manifest = ET.parse(ANDROID / "app/src/main/AndroidManifest.xml")
        self.assertEqual(main_manifest.find("application").get(ns + "label"), "@string/dmAndroidName")
        activities = manifest.findall("application/activity")
        self.assertEqual(len(activities), 2)
        for activity in activities:
            self.assertEqual(activity.get(ns + "permission"), "android.permission.DUMP")
            self.assertEqual(activity.get(ns + "exported"), "true")
            self.assertIsNone(activity.find("intent-filter"))
        self.assertNotIn("DebugScaleActivity", (ANDROID / "app/src/main/AndroidManifest.xml").read_text())
        gradle = (ANDROID / "app/build.gradle").read_text()
        self.assertIn("sourceSets { debug {", gradle)
        self.assertIn("|| prebuilt", gradle)
        self.assertIn("com.lovish.d2rmobile.testprobe", gradle)
        native = (ANDROID / "jni_android.c").read_text()
        arm = native[native.index("Java_com_lovish_d2rmobile_DebugScaleActivity_nativeArm"):native.index("// 走覆盖层")]
        self.assertLess(arm.index("probe_arm("), arm.index("load_env_file(runtime)"))
        self.assertLess(arm.index("load_env_file(runtime)"), arm.index("probe_apply("))
        self.assertIn('open("/proc/self/cmdline"', native)
        self.assertIn("scale_debug_absent(f)", native)
        self.assertIn("!probe_verify(&scale_launch", native)
        self.assertIn("if (scale_launch.phase == PROBE_FRESH) load_env_file(g_runtime);", native)
        self.assertIn("if (scale_launch.phase == PROBE_FRESH)\n#endif\n        settings_probe_requested = debug_environment();", native)
        activity = (ANDROID / "app/src/main/java/com/lovish/d2rmobile/DmActivity.java").read_text()
        self.assertIn("!scaleExperiment() && !libraryLoaded && !savesTransferred", activity)
        self.assertIn("!scaleExperiment() && !libraryLoaded && !ensureImported(importSource, packaged)", activity)
        self.assertIn("!scaleExperiment() && packaged && !ensurePrivateBundle", activity)
        self.assertIn("!scaleExperiment() && (forceSetup", activity)
        self.assertLess(activity.index("if (!armScaleExperiment(ext))"), activity.index("nativeSurface(view.getHolder()"))
        self.assertIn("launchOwnership.newIntent()", activity)
        self.assertIn("return launchOwnership.ordinary()", activity)
        self.assertIn("return launchOwnership.claim(invalidator)", activity)

    def test_java_policy_and_envelope(self):
        # Stubs test parser branches, NOT Android permission enforcement/lifecycle.
        with tempfile.TemporaryDirectory(prefix="dm-scale-java-") as out:
            out = Path(out)
            sources = {
                "android/content/ComponentName.java": """package android.content;
public class ComponentName {
 public String pkg="com.lovish.d2rmobile.testprobe", cls="com.lovish.d2rmobile.DebugScaleActivity";
 public String getPackageName(){return pkg;} public String getClassName(){return cls;}
}""",
                "android/content/Intent.java": """package android.content;
import android.os.Bundle; import java.util.Set;
public class Intent {
 public static final int FLAG_ACTIVITY_NEW_TASK=0x10000000;
 public String action, identifier, type; public Object data, clip, selector, bounds;
 public Set<String> categories; public int flags; public Bundle extras;
 public ComponentName component=new ComponentName();
 public ComponentName getComponent(){return component;}
 public String getAction(){return action;} public Object getData(){return data;}
 public String getType(){return type;} public Object getClipData(){return clip;}
 public Object getSelector(){return selector;} public Object getSourceBounds(){return bounds;}
 public String getIdentifier(){return identifier;} public Set<String> getCategories(){return categories;}
 public int getFlags(){return flags;} public Bundle getExtras(){return extras;}
}""",
                "android/os/Bundle.java": """package android.os;
import java.util.LinkedHashMap; import java.util.Set;
public class Bundle {
 public LinkedHashMap<String,Object> values=new LinkedHashMap<>(); public boolean fds, bad;
 public boolean hasFileDescriptors(){if(bad)throw new IllegalArgumentException();return fds;}
 public Set<String> keySet(){return values.keySet();} public Object get(String k){return values.get(k);}
}""",
                "com/lovish/d2rmobile/DebugScaleActivity.java":
                    "package com.lovish.d2rmobile; public class DebugScaleActivity {}",
                "com/lovish/d2rmobile/DebugScalePrepareActivity.java":
                    "package com.lovish.d2rmobile; public class DebugScalePrepareActivity {}",
                "com/lovish/d2rmobile/ScaleTest.java": """package com.lovish.d2rmobile;
import android.content.Intent; import android.os.Bundle; import java.util.Set;
public class ScaleTest {
 static int checks; static void check(boolean b){checks++;if(!b)throw new AssertionError("case "+checks);}
 static ProbePolicy.Decision arm(ProbePolicy p,String v){return p.arm(true,ProbePolicy.PACKAGE,true,false,true,v);}
 static Intent valid(){Intent i=new Intent();i.action=ProbePolicy.ACTION;i.flags=Intent.FLAG_ACTIVITY_NEW_TASK;
 i.extras=new Bundle();i.extras.values.put(ProbePolicy.KEY,"0.60");
 i.extras.values.put(ProbeSession.TOKEN,"0123456789abcdef0123456789abcdef");return i;}
 public static void main(String[] args) {
 if(args.length==1) {
 if(args[0].equals("issue")) {System.out.println(ProbeSession.prepare());return;}
 check(!ProbeSession.consume(args[0]));System.out.println("PASS cold-process token replay rejected");return;
 }
 check(!ProbeSession.consume("0123456789abcdef0123456789abcdef"));
 String challenge=ProbeSession.prepare();check(challenge!=null && challenge.matches("[0-9a-f]{32}"));
 check(ProbeSession.prepare()==null);check(!ProbeSession.consume("wrong"));check(!ProbeSession.consume(1));
 check(ProbeSession.consume(challenge));check(!ProbeSession.consume(challenge));check(ProbeSession.prepare()==null);
 Intent prep=valid();prep.action=ProbeSession.PREPARE;
 prep.component.cls="com.lovish.d2rmobile.DebugScalePrepareActivity";prep.extras=null;
 check(IntentEnvelope.prepare(prep));prep.extras=new Bundle();check(IntentEnvelope.prepare(prep));
 prep.extras.values.put("other","x");check(!IntentEnvelope.prepare(prep));
 check(!IntentEnvelope.prepare(valid()));
 LaunchOwnership ordinaryOwner=new LaunchOwnership();
 check(ordinaryOwner.ordinary());check(ordinaryOwner.ordinary());
 check(!ordinaryOwner.claim(()->{throw new AssertionError("must not invalidate ordinary process");}));
 ordinaryOwner.newIntent();
 LaunchOwnership experimentOwner=new LaunchOwnership(); final int[] invalidations={0};
 check(experimentOwner.claim(()->invalidations[0]++));
 check(!experimentOwner.claim(()->{}));check(!experimentOwner.ordinary());
 check(invalidations[0]==1);experimentOwner.newIntent();check(invalidations[0]==2);
 check(!new LaunchOwnership().claim(null));
 for(String v:new String[]{"0.60","0.75"}) {ProbePolicy p=new ProbePolicy();
 check(arm(p,v)!=ProbePolicy.Decision.REJECT);check(p.startNativeOnce(true,true,false)==(v.equals("0.60")?60:75));
 check(p.startNativeOnce(true,true,false)==-1);}
 for(String v:new String[]{"","0.6",".60","0.600"," 0.60","0.60 ","0.60\\n","0.75\\0","NaN","Infinity","6e-1","-0.60","0.50","1.00","0.76"})
 check(arm(new ProbePolicy(),v)==ProbePolicy.Decision.REJECT);
 check(new ProbePolicy().arm(false,ProbePolicy.PACKAGE,true,false,true,"0.60")==ProbePolicy.Decision.REJECT);
 check(new ProbePolicy().arm(true,"wrong",true,false,true,"0.60")==ProbePolicy.Decision.REJECT);
 check(new ProbePolicy().arm(true,ProbePolicy.PACKAGE,false,false,true,"0.60")==ProbePolicy.Decision.REJECT);
 check(new ProbePolicy().arm(true,ProbePolicy.PACKAGE,true,true,true,"0.60")==ProbePolicy.Decision.REJECT);
 check(new ProbePolicy().arm(true,ProbePolicy.PACKAGE,true,false,true,0.6)==ProbePolicy.Decision.REJECT);
 ProbePolicy normal=new ProbePolicy();check(normal.ordinaryActivityStarted());check(arm(normal,"0.60")==ProbePolicy.Decision.REJECT);
 for(int n=0;n<3;n++){ProbePolicy p=new ProbePolicy();arm(p,"0.60");check(p.startNativeOnce(n!=0,n!=1,n==2)==-1);}
 ProbePolicy p=new ProbePolicy();arm(p,"0.60");check(!p.newIntentOrRecreation());check(p.startNativeOnce(true,true,false)==-1);
 check("0.60".equals(IntentEnvelope.scale(valid())));
 for(int n=0;n<23;n++){Intent i=valid();switch(n) {
 case 0:i.data=new Object();break;case 1:i.clip=new Object();break;case 2:i.type="text/plain";break;
 case 3:i.selector=new Object();break;case 4:i.bounds=new Object();break;case 5:i.identifier="test";break;
 case 6:i.categories=Set.of("other");break;case 7:i.flags|=1;break;case 8:i.action="other";break;
 case 9:i.extras.fds=true;break;case 10:i.extras.bad=true;break;case 11:i.extras.values.put("other","x");break;
 case 12:i.extras.values.put(ProbePolicy.KEY,0.6);break;case 13:i.extras=null;break;
 case 14:i.component=null;break;case 15:i.component.pkg="wrong";break;case 16:i.component.cls="wrong";break;
 case 17:i.extras.values.clear();break;case 18:i.flags|=0x00100000;break;
 case 19:i.extras.values.put(ProbeSession.TOKEN,"bad");break;
 case 20:i.extras.values.put(ProbeSession.TOKEN,1);break;
 case 21:i.extras.values.remove(ProbeSession.TOKEN);break;
 case 22:i.extras.values.put(ProbeSession.TOKEN,"0123456789ABCDEF0123456789ABCDEF");break;
 }check(IntentEnvelope.scale(i)==null);}
 check(IntentEnvelope.scale(null)==null);
 System.out.println("PASS Java policy/envelope checks="+checks);
 }}""",
            }
            for name, text in sources.items():
                f = out / name
                f.parent.mkdir(parents=True, exist_ok=True)
                f.write_text(text)
            javac = os.environ.get("JAVAC", "javac")
            java = os.environ.get("JAVA", "java")
            run(javac, "-d", out, *out.rglob("*.java"),
                JAVA / "ProbePolicy.java", JAVA / "IntentEnvelope.java",
                JAVA / "ProbeSession.java",
                ANDROID / "app/src/main/java/com/lovish/d2rmobile/LaunchOwnership.java")
            run(java, "-cp", out, "com.lovish.d2rmobile.ScaleTest")
            token = subprocess.check_output(
                [java, "-cp", str(out), "com.lovish.d2rmobile.ScaleTest", "issue"],
                text=True).strip()
            self.assertRegex(token, "^[0-9a-f]{32}$")
            run(java, "-cp", out, "com.lovish.d2rmobile.ScaleTest", token)


if __name__ == "__main__":
    unittest.main()
