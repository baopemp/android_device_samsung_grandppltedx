package fm.a2d.sf;

import android.app.Notification;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.media.AudioManager;
import android.os.Bundle;
import android.os.IBinder;
import android.os.PowerManager;

public class svc_svc extends Service implements svc_tcb, svc_acb {

  private final Context m_context = this;
  private com_api m_com_api = null;
  private svc_tap m_svc_tap = null;
  private svc_aap m_svc_aap = null;
  private final int start_type = START_NOT_STICKY;

  private final String[] plst_freq = new String[com_api.chass_preset_max];
  private final String[] plst_name = new String[com_api.chass_preset_max];
  private int preset_curr = 0;
  private int preset_num = 0;

  private AudioManager m_AM = null;
  private PowerManager pmgr = null;
  private boolean need_audio_start_after_tuner_start = false;
  private boolean tuner_starting = false;

  @Override
  public void onCreate() {
    try {
      m_com_api = new com_api(this);
      com_uti.strict_mode_set(false);
      m_AM = (AudioManager) m_context.getSystemService(Context.AUDIO_SERVICE);

      for (int idx = 0; idx < com_api.chass_preset_max; idx++) {
        String name = com_uti.prefs_get(m_context, "chass_preset_name_" + idx, "");
        String freq = com_uti.prefs_get(m_context, "chass_preset_freq_" + idx, "");
        if (freq != null && freq.length() > 0) {
          plst_freq[idx] = freq;
          plst_name[idx] = name;
          preset_num = idx + 1;
        } else {
          plst_freq[idx] = "";
          plst_name[idx] = "";
        }
      }

      m_com_api.audio_output = com_uti.prefs_get(m_context, "audio_output", "Headset");
      m_com_api.tuner_band = com_uti.prefs_get(m_context, "tuner_band", "EU");
      com_uti.tnru_band_set(m_com_api.tuner_band);
      m_com_api.tuner_stereo = com_uti.prefs_get(m_context, "tuner_stereo", "Stereo");
      m_com_api.tuner_rds_state = com_uti.prefs_get(m_context, "tuner_rds_state", "Start");

      int savedFreq = com_uti.prefs_get(m_context, "tuner_freq", 88500);
      m_com_api.tuner_freq_int = savedFreq;
      m_com_api.tuner_freq = com_uti.tnru_mhz_get(savedFreq);

      m_svc_aap = new svc_aud(m_context, this, m_com_api);
      m_svc_tap = new svc_tnr(m_context, this, m_com_api);
    } catch (Throwable e) {
      com_uti.loge("onCreate exception: " + e);
    }
  }

  @Override
  public void onTaskRemoved(Intent rootIntent) {
    try {
      if (m_svc_aap != null && !"Stop".equals(m_com_api.audio_state)) {
        m_svc_aap.audio_state_set("Stop");
      }
      if (m_svc_tap != null && !"Stop".equals(m_com_api.tuner_state)) {
        m_svc_tap.tuner_set("tuner_state", "Stop");
      }
      foreground_stop();
      stopSelf();
    } catch (Throwable ignored) {}
    super.onTaskRemoved(rootIntent);
  }

  @Override
  public void onDestroy() {
    if (m_svc_aap != null && !"Stop".equals(m_com_api.audio_state)) {
      m_svc_aap.audio_state_set("Stop");
    }
    if (m_svc_tap != null && !"Stop".equals(m_com_api.tuner_state)) {
      m_svc_tap.tuner_set("tuner_state", "Stop");
    }
    foreground_stop();
    m_svc_tap = null;
    m_svc_aap = null;
    super.onDestroy();
  }

  private void foreground_start() {
    startForeground(com_uti.s2_notif_id, new Notification.Builder(m_context).build());
  }

  private void foreground_stop() {
    stopForeground(true);
  }

  @Override
  public IBinder onBind(Intent arg0) {
    return null;
  }

  @Override
  public int onStartCommand(Intent intent, int flags, int startId) {
    try {
      if (intent == null) return start_type;
      String action = intent.getAction();
      if (action == null || !action.equals(com_uti.api_action_id)) return start_type;
      Bundle extras = intent.getExtras();
      if (extras == null) return start_type;

      String val;

      val = extras.getString("tuner_seek_state", "");
      if (val.length() > 0) m_svc_tap.tuner_set("tuner_seek_state", val);

      val = extras.getString("service_seek_state", "");
      if ("Down".equals(val)) {
        if (preset_num <= 1) m_svc_tap.tuner_set("tuner_seek_state", val);
        else preset_next(false);
      } else if ("Up".equals(val)) {
        if (preset_num <= 1) m_svc_tap.tuner_set("tuner_seek_state", val);
        else preset_next(true);
      }

      for (int idx = 0; idx < com_api.chass_preset_max; idx++) {
        String pfreq = extras.getString("chass_preset_freq_" + idx, "");
        String pname = extras.getString("chass_preset_name_" + idx, "");
        if ("delete".equals(pfreq) || "delete".equals(pname)) {
          plst_freq[idx] = "";
          plst_name[idx] = "";
          com_uti.prefs_set(m_context, "chass_preset_freq_" + idx, "");
          com_uti.prefs_set(m_context, "chass_preset_name_" + idx, "");
          int maxIdx = 0;
          for (int k = 0; k < com_api.chass_preset_max; k++) {
            if (plst_freq[k].length() > 0) maxIdx = k + 1;
          }
          preset_num = maxIdx;
        } else if (pfreq.length() > 0) {
          plst_freq[idx] = pfreq;
          plst_name[idx] = pname;
          com_uti.prefs_set(m_context, "chass_preset_freq_" + idx, pfreq);
          com_uti.prefs_set(m_context, "chass_preset_name_" + idx, pname);
          if (preset_num < idx + 1) preset_num = idx + 1;
        }
      }

      val = extras.getString("tuner_state", "");
      if (val.length() > 0) tuner_state_set(val);

      val = extras.getString("tuner_freq", "");
      if (val.length() > 0) tuner_freq_set(val);

      val = extras.getString("tuner_band", "");
      if (val.length() > 0) {
        m_svc_tap.tuner_set("tuner_band", val);
        com_uti.prefs_set(m_context, "tuner_band", val);
        m_com_api.tuner_band = val;
        com_uti.tnru_band_set(val);
      }

      val = extras.getString("tuner_stereo", "");
      if (val.length() > 0) {
        m_svc_tap.tuner_set("tuner_stereo", val);
        com_uti.prefs_set(m_context, "tuner_stereo", val);
      }

      val = extras.getString("tuner_rds_state", "");
      if (val.length() > 0) tuner_rds_state_set(val);

      val = extras.getString("audio_state", "");
      if (val.length() > 0) audio_state_set(val);

      val = extras.getString("audio_output", "");
      if (val.length() > 0) {
        m_com_api.audio_output = val;
        com_uti.prefs_set(m_context, "audio_output", val);
        if ("Start".equals(m_com_api.audio_state)) {
          m_svc_aap.audio_output_set(val, true);
        }
      }

      service_update_send();
    } catch (Throwable e) {
      com_uti.loge("onStartCommand exception: " + e);
    }
    return start_type;
  }

  private void displays_update(String caller) {
    if (pmgr == null) pmgr = (PowerManager) m_context.getSystemService(Context.POWER_SERVICE);
    if (pmgr != null && !pmgr.isScreenOn()) return;
    Intent si = service_update_send();
    m_com_api.api_service_update(si);
  }

  private void tuner_extras_put(Intent intent) {
    intent.putExtra("tuner_state", m_com_api.tuner_state);
    intent.putExtra("tuner_band", m_com_api.tuner_band);

    int ifreq = com_uti.int_get(m_com_api.tuner_freq);
    if (ifreq >= 50000 && ifreq < 500000) {
      m_com_api.tuner_freq = Double.toString((double) ifreq / 1000.0);
      m_com_api.tuner_freq_int = ifreq;
    }
    intent.putExtra("tuner_freq", m_com_api.tuner_freq);
    intent.putExtra("tuner_stereo", m_com_api.tuner_stereo);
    intent.putExtra("tuner_rds_state", m_com_api.tuner_rds_state);
    intent.putExtra("tuner_rssi", m_com_api.tuner_rssi);
    intent.putExtra("tuner_pilot", m_com_api.tuner_pilot);
    intent.putExtra("tuner_rds_pi", m_com_api.tuner_rds_pi);
    intent.putExtra("tuner_rds_picl", m_com_api.tuner_rds_picl);
    intent.putExtra("tuner_rds_ptyn", m_com_api.tuner_rds_ptyn);
    intent.putExtra("tuner_rds_ps", m_com_api.tuner_rds_ps);
    intent.putExtra("tuner_rds_rt", m_com_api.tuner_rds_rt);
  }

  private Intent service_update_send() {
    if (m_svc_aap != null) m_svc_aap.audio_sessid_get();
    Intent intent = new Intent(com_uti.api_result_id);
    for (int ctr = 0; ctr < preset_num; ctr++) {
      intent.putExtra("chass_preset_freq_" + ctr, plst_freq[ctr]);
      intent.putExtra("chass_preset_name_" + ctr, plst_name[ctr]);
    }
    intent.putExtra("audio_state", m_com_api.audio_state);
    intent.putExtra("audio_output", m_com_api.audio_output);
    intent.putExtra("audio_sessid", m_com_api.audio_sessid);
    if (m_svc_tap == null) intent.putExtra("tuner_state", "Stop");
    else tuner_extras_put(intent);
    m_com_api.service_update_send(intent, "", "0");
    return intent;
  }

  private void preset_curr_set(String freq) {
    if (preset_num > 0) {
      for (int ctr = 0; ctr < preset_num; ctr++) {
        if (freq.equals(plst_freq[ctr])) {
          preset_curr = ctr;
          return;
        }
      }
    }
    preset_curr = 0;
  }

  private void preset_curr_fix() {
    if (preset_num < 0) preset_num = 0;
    if (preset_num >= com_api.chass_preset_max) preset_num = com_api.chass_preset_max;
    if (preset_curr < 0) preset_curr = preset_num - 1;
    if (preset_curr > preset_num - 1) preset_curr = 0;
  }

  private void preset_go(int idx) {
    if (preset_num <= 0) return;
    preset_curr = idx;
    preset_curr_fix();
    String freq = plst_freq[preset_curr];
    if (freq != null && freq.length() > 0) tuner_freq_set(freq);
  }

  private void preset_next(boolean up) {
    if (preset_num <= 0) return;
    preset_curr_fix();
    preset_curr_set(m_com_api.tuner_freq);
    preset_curr = up ? preset_curr + 1 : preset_curr - 1;
    preset_go(preset_curr);
  }

  private String audio_state_set(String desired_state) {
    if ("Toggle".equals(desired_state)) {
      desired_state = "Start".equals(m_com_api.audio_state) ? "Pause" : "Start";
    }
    if ("Stop".equals(desired_state) || "Pause".equals(desired_state)) {
      if (m_svc_tap != null) m_svc_tap.tuner_set("tuner_mute", "Mute");
      m_svc_aap.audio_state_set(desired_state);
      return m_com_api.audio_state;
    }
    if (!"Start".equals(desired_state)) return m_com_api.audio_state;
    if ("Start".equals(m_com_api.audio_state)) return m_com_api.audio_state;

    m_com_api.audio_output = com_uti.prefs_get(m_context, "audio_output", m_com_api.audio_output);
    if ("Start".equals(m_com_api.tuner_state)) {
      m_svc_aap.audio_state_set("Start");
    } else {
      need_audio_start_after_tuner_start = true;
      tuner_state_set("Start");
    }
    return m_com_api.audio_state;
  }

  @Override
  public void cb_audio_state(String new_audio_state) {
    if ("Start".equals(new_audio_state)) {
      if (m_svc_tap != null) m_svc_tap.tuner_set("tuner_mute", "Unmute");
    }
    displays_update("cb_audio_state");
  }

  private String tuner_state_set(String desired_state) {
    if ("Toggle".equals(desired_state)) {
      desired_state = "Start".equals(m_com_api.tuner_state) ? "Stop" : "Start";
    }
    if ("Start".equals(desired_state)) {
      if (!"Start".equals(m_com_api.tuner_state) && !tuner_starting) {
        tuner_starting = true;
        m_svc_tap.tuner_set("tuner_state", "Start");
      }
      return m_com_api.tuner_state;
    } else if ("Stop".equals(desired_state)) {
      tuner_starting = false;
      need_audio_start_after_tuner_start = false;
      m_svc_aap.audio_state_set("Stop");
      m_svc_tap.tuner_set("tuner_state", "Stop");
      return m_com_api.tuner_state;
    }
    return m_com_api.tuner_state;
  }

  private void cb_tuner_state(String new_tuner_state) {
    tuner_starting = false;
    if ("Start".equals(new_tuner_state)) {
      service_update_send();
      foreground_start();
      tuner_prefs_init();
      if (need_audio_start_after_tuner_start) {
        need_audio_start_after_tuner_start = false;
        m_svc_aap.audio_state_set("Start");
      }
      return;
    } else if ("Stop".equals(new_tuner_state)) {
      service_update_send();
      foreground_stop();
      stopSelf();
    }
  }

  private void tuner_rds_state_set(String val) {
    m_svc_tap.tuner_set("tuner_rds_state", val);
    com_uti.prefs_set(m_context, "tuner_rds_state", val);
  }

  private void tuner_prefs_init() {
    String band = com_uti.prefs_get(m_context, "tuner_band", "EU");
    m_svc_tap.tuner_set("tuner_band", band);
    m_com_api.tuner_band = band;
    com_uti.tnru_band_set(band);

    String stereo = com_uti.prefs_get(m_context, "tuner_stereo", "Stereo");
    m_svc_tap.tuner_set("tuner_stereo", stereo);

    tuner_rds_state_set(com_uti.prefs_get(m_context, "tuner_rds_state", "Start"));

    int freq = com_uti.prefs_get(m_context, "tuner_freq", 88500);
    tuner_freq_set(Integer.toString(freq));
  }

  private void tuner_freq_set(String freq) {
    int ifreq = com_uti.tnru_band_new_freq_get(freq, m_com_api.tuner_freq_int);
    ifreq = ((ifreq + 25) / 50) * 50;
    m_svc_tap.tuner_set("tuner_freq", Integer.toString(ifreq));
  }

  @Override
  public void cb_tuner_key(String key, String val) {
    if (key == null) return;
    if ("tuner_state".equals(key)) cb_tuner_state(val);
    else if ("tuner_freq".equals(key)) cb_tuner_freq(val);
    else if ("tuner_rssi".equals(key)) displays_update("cb_tuner_rssi");
    else if ("tuner_pilot".equals(key)) displays_update("cb_tuner_pilot");
    else if ("tuner_rds_ps".equals(key)) displays_update("cb_tuner_rds_ps");
    else if ("tuner_rds_rt".equals(key)) displays_update("cb_tuner_rds_rt");
  }

  private void cb_tuner_freq(String freq) {
    m_com_api.tuner_rssi = "";
    m_com_api.tuner_pilot = "";
    m_com_api.tuner_rds_ps = "";
    m_com_api.tuner_rds_rt = "";

    int new_freq = com_uti.tnru_freq_fix(25 + com_uti.tnru_khz_get(freq));
    m_com_api.tuner_freq = com_uti.tnru_mhz_get(new_freq);
    m_com_api.tuner_freq_int = new_freq;

    displays_update("cb_tuner_freq");
    com_uti.prefs_set(m_context, "tuner_freq", new_freq);
  }
}
