package fm.a2d.sf;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.media.AudioManager;
import android.view.KeyEvent;

public class svc_bcr extends BroadcastReceiver {

  @Override
  public void onReceive(Context context, Intent intent) {
    if (intent == null) return;
    if (gui_act.m_com_api == null) gui_act.m_com_api = new com_api(context);
    if (!"Start".equals(gui_act.m_com_api.tuner_state)) return;

    String action = intent.getAction();
    if (AudioManager.ACTION_AUDIO_BECOMING_NOISY.equals(action)) {
      if ("Start".equals(gui_act.m_com_api.audio_state)) {
        gui_act.m_com_api.key_set("audio_state", "Pause");
      }
    } else if (Intent.ACTION_MEDIA_BUTTON.equals(action)) {
      KeyEvent ke = (KeyEvent) intent.getParcelableExtra(Intent.EXTRA_KEY_EVENT);
      if (ke != null && ke.getAction() == KeyEvent.ACTION_DOWN) {
        switch (ke.getKeyCode()) {
          case KeyEvent.KEYCODE_HEADSETHOOK:
          case KeyEvent.KEYCODE_MEDIA_PLAY_PAUSE:
            gui_act.m_com_api.key_set("audio_state", "Toggle");
            break;
          case KeyEvent.KEYCODE_MEDIA_PLAY:
            gui_act.m_com_api.key_set("audio_state", "Start");
            break;
          case KeyEvent.KEYCODE_MEDIA_PAUSE:
            gui_act.m_com_api.key_set("audio_state", "Pause");
            break;
          case KeyEvent.KEYCODE_MEDIA_STOP:
            gui_act.m_com_api.key_set("tuner_state", "Stop");
            break;
          case KeyEvent.KEYCODE_MEDIA_PREVIOUS:
            gui_act.m_com_api.key_set("service_seek_state", "Down");
            break;
          case KeyEvent.KEYCODE_MEDIA_NEXT:
            gui_act.m_com_api.key_set("service_seek_state", "Up");
            break;
        }
      }
    }
  }
}
