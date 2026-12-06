package fm.a2d.sf;

import android.content.Context;
import android.content.SharedPreferences;
import android.content.pm.PackageInfo;
import android.os.StrictMode;
import android.telephony.TelephonyManager;
import android.util.Log;

import java.lang.reflect.Method;

public final class com_uti {

  public static final String api_result_id = "fm.a2d.sf.result.get";
  public static final String api_action_id = "fm.a2d.sf.action.set";
  public static final String prefs_file = "s2_prefs";
  private static final int prefs_mode = Context.MODE_PRIVATE;

  public static final int s2_notif_id = 1963;

  public static int band_freq_lo = 87500;
  public static int band_freq_hi = 108000;
  public static int band_freq_inc = 100;
  public static int band_freq_odd = 0;

  private static final String LOG_TAG = "sf_mtk";

  public static final int FOR_MEDIA = 1;
  public static final int FORCE_NONE = 0;
  public static final int FORCE_SPEAKER = 1;

  public static void logv(String text) {
  }

  public static void logd(String text) {
    Log.d(LOG_TAG, callerTag() + ": " + text);
  }

  public static void logw(String text) {
    Log.w(LOG_TAG, callerTag() + ": " + text);
  }

  public static void loge(String text) {
    Log.e(LOG_TAG, callerTag() + ": " + text);
  }

  private static String callerTag() {
    try {
      StackTraceElement el = new Exception().getStackTrace()[2];
      return el.getClassName() + "." + el.getMethodName();
    } catch (Throwable t) {
      return "sf";
    }
  }

  public static void strict_mode_set(boolean strict) {
    if (!strict) {
      StrictMode.setThreadPolicy(new StrictMode.ThreadPolicy.Builder().permitAll().build());
    }
  }

  public static String app_version_get(Context act) {
    try {
      PackageInfo info = act.getPackageManager().getPackageInfo(act.getPackageName(), 0);
      return info.versionName != null ? info.versionName : "1.0";
    } catch (Throwable t) {
      return "1.0";
    }
  }

  public static String country_get(Context context) {
    String cc = "DE";
    try {
      TelephonyManager mngr = (TelephonyManager) context.getSystemService(Context.TELEPHONY_SERVICE);
      if (mngr != null) {
        String nci = mngr.getNetworkCountryIso();
        String sci = mngr.getSimCountryIso();
        if (nci != null && nci.length() > 0) cc = nci;
        else if (sci != null && sci.length() > 0) cc = sci;
      }
    } catch (Throwable ignored) {}
    return cc;
  }

  public static long long_get(String val) {
    return long_get(val, 0);
  }

  public static long long_get(String val, long def) {
    try {
      if (val == null || val.length() == 0) return def;
      return Long.parseLong(val);
    } catch (Throwable t) {
      return def;
    }
  }

  public static int int_get(String val) {
    return int_get(val, 0);
  }

  public static int int_get(String val, int def) {
    try {
      if (val == null || val.length() == 0) return def;
      return (int) Double.parseDouble(val);
    } catch (Throwable t) {
      return def;
    }
  }

  public static double double_get(String val) {
    return double_get(val, 0.0);
  }

  public static double double_get(String val, double def) {
    try {
      if (val == null || val.length() == 0) return def;
      return Double.parseDouble(val);
    } catch (Throwable t) {
      return def;
    }
  }

  public static long quiet_ms_sleep(long ms) {
    try {
      Thread.sleep(ms);
      return ms;
    } catch (InterruptedException e) {
      return 0;
    }
  }

  public static long ms_sleep(long ms) {
    return quiet_ms_sleep(ms);
  }

  public static long tmr_ms_get() {
    return System.nanoTime() / 1000000L;
  }

  public static long utc_ms_get() {
    return System.currentTimeMillis();
  }

  public static SharedPreferences sp_get(Context context) {
    return context.getSharedPreferences(prefs_file, prefs_mode);
  }

  public static int prefs_get(Context context, String key, int def_int) {
    return int_get(prefs_get(context, key, Integer.toString(def_int)), def_int);
  }

  public static String prefs_get(Context context, String key, String def) {
    String res = def;
    try {
      SharedPreferences sp = sp_get(context);
      if (sp != null) {
        res = sp.getString(key, def);
        if (res == null || res.length() == 0) res = def;
      }
    } catch (Throwable ignored) {}
    return res;
  }

  public static void prefs_set(Context context, String key, int val_int) {
    prefs_set(context, key, Integer.toString(val_int));
  }

  public static void prefs_set(Context context, String key, String val) {
    try {
      SharedPreferences sp = sp_get(context);
      if (sp != null) {
        SharedPreferences.Editor ed = sp.edit();
        ed.putString(key, val);
        ed.commit();
      }
    } catch (Throwable ignored) {}
  }

  public static int setForceUse(final int usage, final int config) {
    int ret = -9;
    try {
      Class<?> audioSystem = Class.forName("android.media.AudioSystem");
      Method m = audioSystem.getMethod("setForceUse", int.class, int.class);
      ret = (Integer) m.invoke(audioSystem, usage, config);
    } catch (Throwable t) {
      loge("setForceUse failed: " + t);
    }
    return ret;
  }

  public static int getForceUse(final int usage) {
    int ret = -9;
    try {
      Class<?> audioSystem = Class.forName("android.media.AudioSystem");
      Method m = audioSystem.getMethod("getForceUse", int.class);
      ret = (Integer) m.invoke(audioSystem, usage);
    } catch (Throwable t) {
      loge("getForceUse failed: " + t);
    }
    return ret;
  }

  public static int tnru_band_set(String band) {
    band_freq_lo = 87500;
    band_freq_hi = 108000;
    band_freq_inc = 100;
    band_freq_odd = 0;

    if ("US".equals(band)) {
      band_freq_inc = 200;
      band_freq_odd = 1;
    } else if ("UU".equals(band)) {
      band_freq_lo = 76000;
    }
    return 0;
  }

  private static int band_freq_updn_get(int tuner_freq_int, boolean up) {
    if (up) return tnru_freq_enforce(tuner_freq_int + band_freq_inc);
    return tnru_freq_enforce(tuner_freq_int - band_freq_inc);
  }

  public static String tnru_mhz_get(int freq) {
    int inc = 50;
    freq += inc / 2;
    freq = (freq / inc) * inc;
    double dfreq = Math.rint((double) freq) / 1000.0;
    return Double.toString(dfreq);
  }

  public static int tnru_khz_get(String freq) {
    double dfreq = double_get(freq);
    if (dfreq >= 5000 && dfreq <= 49999) dfreq *= 10;
    else if (dfreq >= 500 && dfreq <= 4999) dfreq *= 100;
    else if (dfreq >= 50 && dfreq <= 499) dfreq *= 1000;
    return (int) dfreq;
  }

  public static int tnru_band_new_freq_get(String freq, int tuner_freq_int) {
    if ("Down".equals(freq)) return band_freq_updn_get(tuner_freq_int, false);
    if ("Up".equals(freq)) return band_freq_updn_get(tuner_freq_int, true);
    return tnru_khz_get(freq);
  }

  public static int tnru_freq_fix(int freq) {
    return tnru_freq_fix_inc(freq, band_freq_inc);
  }

  public static int tnru_freq_fix_inc(int freq, int inc) {
    if (band_freq_odd != 0) {
      freq += inc / 2;
      freq = (freq / inc) * inc;
      freq -= inc / 2;
    } else {
      freq = (freq / inc) * inc;
    }
    return freq;
  }

  public static int tnru_freq_enforce(int freq) {
    if (freq < band_freq_lo) freq = band_freq_hi;
    if (freq > band_freq_hi) freq = band_freq_lo;
    return tnru_freq_fix(freq);
  }
}
