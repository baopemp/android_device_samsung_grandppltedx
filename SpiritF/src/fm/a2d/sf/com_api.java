package fm.a2d.sf;

import android.app.PendingIntent;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.os.Bundle;

public class com_api {

  public static Context m_context = null;

  public String chass_phase = "Pre Init";
  public String chass_phtmo = "0";

  public static final int chass_preset_max = 16;
  public String[] chass_preset_freq = {"", "", "", "", "", "", "", "", "", "", "", "", "", "", "", ""};
  public String[] chass_preset_name = {"", "", "", "", "", "", "", "", "", "", "", "", "", "", "", ""};

  public String audio_state = "Stop";
  public String audio_mode = "Digital";
  public String audio_output = "Headset";
  public String audio_stereo = "Stereo";
  public String audio_record_state = "Stop";
  public String audio_sessid = "0";

  public String tuner_state = "Stop";
  public String tuner_api_state = "Stop";
  public String tuner_band = "EU";
  public String tuner_freq = "88.5";
  public int tuner_freq_int = 88500;
  public String tuner_stereo = "Stereo";
  public String tuner_thresh = "";
  public String tuner_seek_state = "Stop";
  public String tuner_rds_state = "Start";
  public String tuner_rds_af_state = "Stop";
  public String tuner_rds_ta_state = "Stop";
  public String tuner_rssi = "";
  public String tuner_qual = "";
  public String tuner_pilot = "";
  public String tuner_rds_pi = "";
  public String tuner_rds_picl = "";
  public String tuner_rds_pt = "";
  public String tuner_rds_ptyn = "";
  public String tuner_rds_ps = "FM Radio";
  public String tuner_rds_rt = "";

  private static int request_code = 777;

  public com_api(Context context) {
    m_context = context;
  }

  public static PendingIntent pend_intent_get(Context context, String key, String val) {
    Intent intent = new Intent(com_uti.api_action_id);
    intent.setClass(context, svc_svc.class);
    intent.putExtra(key, val);
    request_code++;
    return PendingIntent.getService(context, request_code, intent, PendingIntent.FLAG_UPDATE_CURRENT);
  }

  public void key_set(String key, String val, String key2, String val2) {
    Intent intent = new Intent(com_uti.api_action_id);
    intent.setClass(m_context, svc_svc.class);
    intent.putExtra(key, val);
    intent.putExtra(key2, val2);
    if (m_context != null) m_context.startService(intent);
  }

  public void key_set(String key, String val) {
    try {
      Intent intent = new Intent(com_uti.api_action_id);
      intent.setComponent(new ComponentName("fm.a2d.sf", "fm.a2d.sf.svc_svc"));
      intent.putExtra(key, val);
      if (m_context != null) m_context.startService(intent);
    } catch (Throwable e) {
      com_uti.loge("key_set exception: " + e);
    }
  }

  public Intent service_update_send(Intent intent, String phase, String cdown) {
    chass_phase = phase;
    chass_phtmo = cdown;
    if (intent == null) intent = new Intent(com_uti.api_result_id);
    intent.putExtra("chass_phase", chass_phase);
    intent.putExtra("chass_phtmo", chass_phtmo);
    try {
      m_context.sendStickyBroadcast(intent);
    } catch (Throwable e) {
      com_uti.loge("sendStickyBroadcast failed: " + e);
    }
    com_uti.quiet_ms_sleep(10);
    return intent;
  }

  public void api_service_update(Intent intent) {
    if (intent == null) return;
    Bundle extras = intent.getExtras();
    if (extras == null) return;

    chass_phase = extras.getString("chass_phase", "");
    chass_phtmo = extras.getString("chass_phtmo", "");

    for (int ctr = 0; ctr < chass_preset_max; ctr++) {
      String pf = extras.getString("chass_preset_freq_" + ctr, "extra_detect");
      String pn = extras.getString("chass_preset_name_" + ctr, "extra_detect");
      if (!"extra_detect".equals(pf)) chass_preset_freq[ctr] = pf;
      if (!"extra_detect".equals(pn)) chass_preset_name[ctr] = pn;
    }

    String v;
    if (!"extra_detect".equals(v = extras.getString("audio_state", "extra_detect"))) audio_state = v;
    if (!"extra_detect".equals(v = extras.getString("audio_output", "extra_detect"))) audio_output = v;
    if (!"extra_detect".equals(v = extras.getString("audio_stereo", "extra_detect"))) audio_stereo = v;
    if (!"extra_detect".equals(v = extras.getString("audio_sessid", "extra_detect"))) audio_sessid = v;

    if (!"extra_detect".equals(v = extras.getString("tuner_state", "extra_detect"))) tuner_state = v;
    if (!"extra_detect".equals(v = extras.getString("tuner_band", "extra_detect"))) tuner_band = v;
    if (!"extra_detect".equals(v = extras.getString("tuner_freq", "extra_detect"))) tuner_freq = v;
    if (!"extra_detect".equals(v = extras.getString("tuner_stereo", "extra_detect"))) tuner_stereo = v;
    if (!"extra_detect".equals(v = extras.getString("tuner_seek_state", "extra_detect"))) tuner_seek_state = v;
    if (!"extra_detect".equals(v = extras.getString("tuner_rds_state", "extra_detect"))) tuner_rds_state = v;
    if (!"extra_detect".equals(v = extras.getString("tuner_rssi", "extra_detect"))) tuner_rssi = v;
    if (!"extra_detect".equals(v = extras.getString("tuner_pilot", "extra_detect"))) tuner_pilot = v;
    if (!"extra_detect".equals(v = extras.getString("tuner_rds_pi", "extra_detect"))) tuner_rds_pi = v;
    if (!"extra_detect".equals(v = extras.getString("tuner_rds_picl", "extra_detect"))) tuner_rds_picl = v;
    if (!"extra_detect".equals(v = extras.getString("tuner_rds_ptyn", "extra_detect"))) tuner_rds_ptyn = v;
    if (!"extra_detect".equals(v = extras.getString("tuner_rds_ps", "extra_detect"))) tuner_rds_ps = v;
    if (!"extra_detect".equals(v = extras.getString("tuner_rds_rt", "extra_detect"))) tuner_rds_rt = v;
  }
}
