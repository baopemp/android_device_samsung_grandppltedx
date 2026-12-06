package com.android.fmradio;

public class FmNative {
    private static boolean sLoaded = false;

    static {
        try {
            System.loadLibrary("fmjni");
            sLoaded = true;
        } catch (Throwable ignored) {
            sLoaded = false;
        }
    }

    public static boolean isLoaded() {
        return sLoaded;
    }

    public static native boolean openDev();
    public static native boolean closeDev();
    public static native boolean powerUp(float frequency);
    public static native boolean powerDown(int type);
    public static native boolean tune(float frequency);
    public static native float seek(float frequency, boolean isUp);
    public static native short[] autoScan();
    public static native boolean stopScan();
    public static native int setRds(boolean rdsOn);
    public static native short readRds();
    public static native byte[] getPs();
    public static native byte[] getLrText();
    public static native short activeAf();
    public static native int setMute(boolean mute);
    public static native int isRdsSupport();
    public static native int switchAntenna(int antenna);
    public static native boolean stereoMono();
    public static native boolean setStereoMono(boolean isMono);
    public static native int readRssi();
    public static native short readCapArray();
    public static native short readRdsBler();
    public static native short[] emcmd(short[] val);
    public static native boolean emsetth(int type, int val);
    public static native int[] getHardwareVersion();
}
