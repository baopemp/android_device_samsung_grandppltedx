package fm.a2d.sf;

import android.content.Context;
import android.media.AudioManager;
import android.os.Handler;
import android.os.Looper;

import com.android.fmradio.FmNative;

import java.util.Timer;
import java.util.TimerTask;

public class svc_tnr implements svc_tap {

  private final svc_tcb m_svc_tcb;
  private final com_api m_com_api;
  private final Handler m_hndlr = new Handler(Looper.getMainLooper());
  private final AudioManager m_AM;

  private Timer poll_tmr = null;
  private boolean m_dev_open = false;
  private boolean m_powered = false;
  private int m_freq_khz = 88500;

  public svc_tnr(Context c, svc_tcb cb_tnr, com_api svc_com_api) {
    m_svc_tcb = cb_tnr;
    m_com_api = svc_com_api;
    m_AM = (AudioManager) c.getSystemService(Context.AUDIO_SERVICE);
  }

  private void post_cb(final String key, final String val) {
    if (m_svc_tcb == null) return;
    m_hndlr.post(new Runnable() {
      @Override
      public void run() {
        m_svc_tcb.cb_tuner_key(key, val);
      }
    });
  }

  @Override
  public String tuner_get(String key) {
    if (key == null) return "";
    if ("tuner_band".equals(key)) return m_com_api.tuner_band;
    if ("tuner_freq".equals(key)) return String.valueOf(m_freq_khz);
    if ("tuner_state".equals(key)) return m_powered ? "Start" : "Stop";
    if ("tuner_api_state".equals(key)) return m_dev_open ? "Start" : "Stop";
    if ("tuner_stereo".equals(key)) return m_com_api.tuner_stereo;
    if ("tuner_seek_state".equals(key)) return m_com_api.tuner_seek_state;
    if ("tuner_rds_state".equals(key)) return m_com_api.tuner_rds_state;
    if ("tuner_rssi".equals(key)) return m_com_api.tuner_rssi;
    if ("tuner_pilot".equals(key)) return m_com_api.tuner_pilot;
    if ("tuner_rds_ps".equals(key)) return m_com_api.tuner_rds_ps;
    if ("tuner_rds_rt".equals(key)) return m_com_api.tuner_rds_rt;
    return "";
  }

  @Override
  public String tuner_set(String key, String val) {
    if (key == null) return "";
    if (val == null) val = "";

    if ("tuner_state".equals(key)) {
      return tuner_state_set(val);
    } else if ("tuner_api_state".equals(key)) {
      return tuner_api_state_set(val);
    } else if ("tuner_freq".equals(key)) {
      int khz = parseFreqKhz(val);
      if (khz >= com_uti.band_freq_lo && khz <= com_uti.band_freq_hi) {
        m_freq_khz = khz;
        m_com_api.tuner_freq = Double.toString(khz / 1000.0);
        m_com_api.tuner_freq_int = khz;
        if (m_powered && FmNative.isLoaded()) {
          final float mhz = khz / 1000.0f;
          new Thread(new Runnable() {
            @Override
            public void run() {
              FmNative.tune(mhz);
              FmNative.setMute(!"Start".equalsIgnoreCase(m_com_api.audio_state));
            }
          }).start();
        }
        post_cb("tuner_freq", String.valueOf(khz));
      }
      return String.valueOf(m_freq_khz);
    } else if ("tuner_seek_state".equals(key)) {
      if (m_powered && FmNative.isLoaded() && ("Up".equalsIgnoreCase(val) || "Down".equalsIgnoreCase(val))) {
        final boolean up = "Up".equalsIgnoreCase(val);
        final float cur = m_freq_khz / 1000.0f;
        m_com_api.tuner_seek_state = val;
        new Thread(new Runnable() {
          @Override
          public void run() {
            FmNative.setMute(true);
            float found = FmNative.seek(cur, up);
            int minMhz10 = com_uti.band_freq_lo / 100;
            int maxMhz10 = com_uti.band_freq_hi / 100;
            int found10 = Math.round(found * 10.0f);
            if (found10 >= minMhz10 && found10 <= maxMhz10) {
              m_freq_khz = found10 * 100;
              m_com_api.tuner_freq = Double.toString(m_freq_khz / 1000.0);
              m_com_api.tuner_freq_int = m_freq_khz;
              post_cb("tuner_freq", String.valueOf(m_freq_khz));
            }
            FmNative.setMute(!"Start".equalsIgnoreCase(m_com_api.audio_state));
            m_com_api.tuner_seek_state = "Stop";
            post_cb("tuner_seek_state", "Stop");
          }
        }).start();
      }
      return val;
    } else if ("tuner_mute".equals(key)) {
      if (m_powered && FmNative.isLoaded()) {
        FmNative.setMute("Mute".equalsIgnoreCase(val));
      }
      return val;
    } else if ("tuner_stereo".equals(key)) {
      m_com_api.tuner_stereo = val;
      if (m_powered && FmNative.isLoaded()) {
        FmNative.setStereoMono("Mono".equalsIgnoreCase(val));
      }
      return val;
    } else if ("tuner_rds_state".equals(key)) {
      m_com_api.tuner_rds_state = val;
      if (m_powered && FmNative.isLoaded()) {
        FmNative.setRds("Start".equalsIgnoreCase(val));
      }
      return val;
    } else if ("tuner_band".equals(key)) {
      m_com_api.tuner_band = val;
      return val;
    }
    return val;
  }

  private int parseFreqKhz(String val) {
    try {
      if (val.contains(".")) {
        float f = Float.parseFloat(val);
        return Math.round(f * 10.0f) * 100;
      }
      int iv = Integer.parseInt(val);
      if (iv < 2000) return iv * 100;
      return iv;
    } catch (Throwable t) {
      return m_freq_khz;
    }
  }

  private String tuner_api_state_set(String state) {
    if ("Start".equalsIgnoreCase(state)) {
      if (!m_dev_open && FmNative.isLoaded()) {
        m_dev_open = FmNative.openDev();
      }
      m_com_api.tuner_api_state = m_dev_open ? "Start" : "Stop";
      post_cb("tuner_api_state", m_com_api.tuner_api_state);
      return m_com_api.tuner_api_state;
    } else {
      tuner_state_set("Stop");
      return "Stop";
    }
  }

  private String tuner_state_set(String state) {
    if ("Start".equalsIgnoreCase(state)) {
      if (m_powered) {
        post_cb("tuner_state", "Start");
        return "Start";
      }
      int cur = parseFreqKhz(m_com_api.tuner_freq);
      if (cur >= com_uti.band_freq_lo && cur <= com_uti.band_freq_hi) m_freq_khz = cur;
      final float mhz = m_freq_khz / 1000.0f;
      m_com_api.tuner_state = "Starting";
      post_cb("tuner_state", "Starting");
      new Thread(new Runnable() {
        @Override
        public void run() {
          boolean ok = false;
          if (FmNative.isLoaded()) {
            if (!m_dev_open) m_dev_open = FmNative.openDev();
            if (m_dev_open) {
              ok = FmNative.powerUp(mhz);
              if (ok) {
                int ant = (m_AM != null && m_AM.isWiredHeadsetOn()) ? 0 : 1;
                FmNative.switchAntenna(ant);
                FmNative.setStereoMono("Mono".equalsIgnoreCase(m_com_api.tuner_stereo));
                FmNative.setRds(!"Stop".equalsIgnoreCase(m_com_api.tuner_rds_state));
                FmNative.setMute(false);
              }
            }
          }
          m_powered = ok;
          m_com_api.tuner_api_state = m_dev_open ? "Start" : "Stop";
          m_com_api.tuner_state = ok ? "Start" : "Stop";
          post_cb("tuner_api_state", m_com_api.tuner_api_state);
          post_cb("tuner_state", m_com_api.tuner_state);
          if (ok) {
            post_cb("tuner_freq", String.valueOf(m_freq_khz));
            startPolling();
          }
        }
      }).start();
      return "Starting";
    } else {
      stopPolling();
      if (m_powered && FmNative.isLoaded()) {
        FmNative.setMute(true);
        FmNative.powerDown(0);
        m_powered = false;
      }
      if (m_dev_open && FmNative.isLoaded()) {
        FmNative.closeDev();
        m_dev_open = false;
      }
      m_com_api.tuner_state = "Stop";
      m_com_api.tuner_api_state = "Stop";
      post_cb("tuner_state", "Stop");
      return "Stop";
    }
  }

  private void startPolling() {
    stopPolling();
    poll_tmr = new Timer("fm_poll", true);
    poll_tmr.schedule(new TimerTask() {
      @Override
      public void run() {
        if (!m_powered || !FmNative.isLoaded()) return;
        try {
          int rssi = FmNative.readRssi();
          String rssiStr = String.valueOf(rssi);
          if (!rssiStr.equals(m_com_api.tuner_rssi)) {
            m_com_api.tuner_rssi = rssiStr;
            post_cb("tuner_rssi", rssiStr);
          }

          String pilotStr = FmNative.stereoMono() ? "Stereo" : "Mono";
          if (!pilotStr.equals(m_com_api.tuner_pilot)) {
            m_com_api.tuner_pilot = pilotStr;
            post_cb("tuner_pilot", pilotStr);
          }

          if (!"Stop".equalsIgnoreCase(m_com_api.tuner_rds_state)) {
            FmNative.readRds();
            byte[] ps = FmNative.getPs();
            if (ps != null && ps.length > 0) {
              String s = new String(ps).trim();
              if (s.length() > 0 && !s.equals(m_com_api.tuner_rds_ps)) {
                m_com_api.tuner_rds_ps = s;
                post_cb("tuner_rds_ps", s);
              }
            }
            byte[] rt = FmNative.getLrText();
            if (rt != null && rt.length > 0) {
              String s = new String(rt).trim();
              if (s.length() > 0 && !s.equals(m_com_api.tuner_rds_rt)) {
                m_com_api.tuner_rds_rt = s;
                post_cb("tuner_rds_rt", s);
              }
            }
          }
        } catch (Throwable ignored) {}
      }
    }, 800, 1200);
  }

  private void stopPolling() {
    if (poll_tmr != null) {
      poll_tmr.cancel();
      poll_tmr = null;
    }
  }
}
