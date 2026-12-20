package com.zyybug.projectsimulation;

import android.app.NativeActivity;

/**
 * Android 14 rejects a non-system APK whose dex is empty ("code is missing"), so the
 * app needs at least one class. NativeActivity itself still loads libmain.so through
 * the android.app.lib_name meta-data, so this subclass adds no behaviour.
 */
public class MainActivity extends NativeActivity {
}
