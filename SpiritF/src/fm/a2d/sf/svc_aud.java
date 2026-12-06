package fm.a2d.sf;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.media.AudioFormat;
import android.media.AudioManager;
import android.media.AudioTrack;

public class svc_aud implements svc_aap, AudioManager.OnAudioFocusChangeListener {

  public static final int audio_stream = AudioManager.STREAM_MUSIC;
  private static final String ACTION_VOLUME_CHANGED = "android.media.VOLUME_CHANGED_ACTION";

  private final AudioManager m_AM;
  private final Context m_context;
  private final svc_acb m_svc_acb;
  private final com_api m_com_api;

  private AudioTrack m_silence_track = null;
  private BroadcastReceiver m_vol_bcr = null;
  private boolean m_started = false;

  public svc_aud(Context c, svc_acb cb_aud, com_api svc_com_api) {
    m_context = c;
    m_svc_acb = cb_aud;
    m_com_api = svc_com_api;
    m_AM = (AudioManager) c.getSystemService(Context.AUDIO_SERVICE);
  }

  private void startSilentTrack() {
    stopSilentTrack();
    try {
      int sr = 48000;
      int minBytes = AudioTrack.getMinBufferSize(sr, AudioFormat.CHANNEL_OUT_STEREO, AudioFormat.ENCODING_PCM_16BIT);
      int bytes = Math.max(minBytes, 19200);
      bytes = (bytes + 3) & ~3;
      int frames = bytes / 4;
      byte[] silence = new byte[bytes];
      AudioTrack track = new AudioTrack(
          audio_stream,
          sr,
          AudioFormat.CHANNEL_OUT_STEREO,
          AudioFormat.ENCODING_PCM_16BIT,
          bytes,
          AudioTrack.MODE_STATIC);
      int written = track.write(silence, 0, bytes);
      if (written > 0 && track.getState() == AudioTrack.STATE_INITIALIZED) {
        track.setLoopPoints(0, frames, -1);
        track.play();
        m_silence_track = track;
        m_com_api.audio_sessid = Integer.toString(track.getAudioSessionId());
      } else {
        com_uti.loge("AudioTrack init failed state=" + track.getState() + " written=" + written);
        track.release();
      }
    } catch (Throwable t) {
      com_uti.loge("startSilentTrack failed: " + t);
    }
  }

  private void stopSilentTrack() {
    if (m_silence_track != null) {
      try {
        m_silence_track.pause();
        m_silence_track.flush();
        m_silence_track.stop();
        m_silence_track.release();
      } catch (Throwable ignored) {}
      m_silence_track = null;
    }
    m_com_api.audio_sessid = "0";
  }

  private void applyRouting(boolean speaker) {
    if (m_AM == null) return;
    try {
      m_AM.setMode(AudioManager.MODE_NORMAL);
      m_AM.setParameters(speaker ? "fm_force_speaker=1" : "fm_force_speaker=0");
    } catch (Throwable t) {
      com_uti.loge("applyRouting failed: " + t);
    }
  }

  private void applyFmVolume() {
    if (m_AM == null) return;
    try {
      int cur = m_AM.getStreamVolume(audio_stream);
      int max = m_AM.getStreamMaxVolume(audio_stream);
      float vol = (max > 0) ? Math.min(1.0f, Math.max(0.0f, (float) cur / (float) max)) : 1.0f;
      m_AM.setParameters("FMRadioVol=" + vol);
      m_AM.setParameters(vol > 0.0f ? "fm_radio_mute=0" : "fm_radio_mute=1");
    } catch (Throwable t) {
      com_uti.loge("applyFmVolume failed: " + t);
    }
  }

  private void registerVolumeReceiver() {
    if (m_vol_bcr != null || m_context == null) return;
    m_vol_bcr = new BroadcastReceiver() {
      @Override
      public void onReceive(Context context, Intent intent) {
        if (m_started) applyFmVolume();
      }
    };
    try {
      IntentFilter f = new IntentFilter(ACTION_VOLUME_CHANGED);
      m_context.registerReceiver(m_vol_bcr, f);
    } catch (Throwable t) {
      m_vol_bcr = null;
    }
  }

  private void unregisterVolumeReceiver() {
    if (m_vol_bcr != null && m_context != null) {
      try {
        m_context.unregisterReceiver(m_vol_bcr);
      } catch (Throwable ignored) {}
      m_vol_bcr = null;
    }
  }

  @Override
  public String audio_sessid_get() {
    return m_com_api.audio_sessid;
  }

  @Override
  public String audio_state_set(String new_state) {
    if (new_state == null || m_AM == null) return m_com_api.audio_state;

    if (new_state.equalsIgnoreCase("Start")) {
      m_AM.requestAudioFocus(this, audio_stream, AudioManager.AUDIOFOCUS_GAIN);
      boolean spk = "Speaker".equalsIgnoreCase(m_com_api.audio_output);
      startSilentTrack();
      com_uti.quiet_ms_sleep(30);
      m_AM.setParameters("fm_owner_pid=" + android.os.Process.myPid());
      applyRouting(spk);
      m_AM.setParameters("fm_mode=on");
      m_AM.setParameters("fm_radio_volume=on");
      if (spk) applyRouting(true);
      applyFmVolume();
      registerVolumeReceiver();
      m_started = true;
      m_com_api.audio_state = "Start";
    } else if (new_state.equalsIgnoreCase("Pause")) {
      m_started = false;
      applyRouting(false);
      try {
        m_AM.setParameters("fm_radio_mute=1");
        m_AM.setParameters("fm_radio_volume=off");
        m_AM.setParameters("fm_mode=off");
        m_AM.setParameters("fm_owner_pid=0");
      } catch (Throwable ignored) {}
      stopSilentTrack();
      m_com_api.audio_state = "Pause";
    } else {
      m_started = false;
      unregisterVolumeReceiver();
      applyRouting(false);
      try {
        m_AM.setParameters("fm_radio_mute=1");
        m_AM.setParameters("fm_radio_volume=off");
        m_AM.setParameters("fm_mode=off");
        m_AM.setParameters("fm_owner_pid=0");
      } catch (Throwable ignored) {}
      stopSilentTrack();
      try {
        m_AM.abandonAudioFocus(this);
      } catch (Throwable ignored) {}
      m_com_api.audio_state = "Stop";
    }

    if (m_svc_acb != null) m_svc_acb.cb_audio_state(m_com_api.audio_state);
    return m_com_api.audio_state;
  }

  @Override
  public String audio_mode_set(String new_mode) {
    if (new_mode != null) m_com_api.audio_mode = new_mode;
    return m_com_api.audio_mode;
  }

  @Override
  public String audio_output_set(String new_output, boolean start_set) {
    if (new_output != null) m_com_api.audio_output = new_output;
    if ("Start".equalsIgnoreCase(m_com_api.audio_state) && m_AM != null) {
      boolean spk = "Speaker".equalsIgnoreCase(m_com_api.audio_output);
      applyRouting(spk);
      com_uti.quiet_ms_sleep(15);
      m_AM.setParameters("fm_radio_volume=on");
      applyFmVolume();
    }
    return m_com_api.audio_output;
  }

  @Override
  public String audio_stereo_set(String new_stereo) {
    if (new_stereo != null) m_com_api.audio_stereo = new_stereo;
    return m_com_api.audio_stereo;
  }

  @Override
  public String audio_record_state_set(String new_record_state) {
    m_com_api.audio_record_state = "Stop";
    return m_com_api.audio_record_state;
  }

  @Override
  public String audio_digital_amp_set() {
    return "1";
  }

  @Override
  public void onAudioFocusChange(int focusChange) {
    if (focusChange == AudioManager.AUDIOFOCUS_LOSS || focusChange == AudioManager.AUDIOFOCUS_LOSS_TRANSIENT) {
      audio_state_set("Pause");
    } else if (focusChange == AudioManager.AUDIOFOCUS_GAIN) {
      if ("Start".equalsIgnoreCase(m_com_api.tuner_state)) {
        audio_state_set("Start");
      }
    }
  }
}
