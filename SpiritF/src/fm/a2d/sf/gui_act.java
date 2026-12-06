package fm.a2d.sf;

import android.app.Activity;
import android.app.Dialog;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.os.Bundle;
import android.view.Menu;
import android.view.MenuItem;
import android.view.View;

public class gui_act extends Activity {

  public static Context m_context = null;
  public static com_api m_com_api = null;

  private gui_gap m_gui_gap = null;
  private static BroadcastReceiver m_gap_bcr = null;

  public gui_act() {
    m_context = this;
    if (m_com_api == null) m_com_api = new com_api(this);
  }

  @Override
  protected void onCreate(Bundle savedInstanceState) {
    m_context = this;
    if (m_com_api == null) m_com_api = new com_api(m_context);
    super.onCreate(savedInstanceState);
    setVolumeControlStream(svc_aud.audio_stream);
    gap_bcr_start();
    gui_start();
  }

  @Override
  public void onDestroy() {
    gap_bcr_stop();
    gui_stop();
    super.onDestroy();
  }

  private void gui_stop() {
    if (m_gui_gap != null) {
      m_gui_gap.gap_state_set("Stop");
      m_gui_gap = null;
    }
  }

  private void gui_start() {
    m_gui_gap = new gui_gui(m_context, m_com_api);
    if (!m_gui_gap.gap_state_set("Start")) m_gui_gap = null;
  }

  private void gap_bcr_stop() {
    if (m_gap_bcr != null && m_context != null) {
      try {
        m_context.unregisterReceiver(m_gap_bcr);
      } catch (Throwable ignored) {}
      m_gap_bcr = null;
    }
  }

  private void gap_bcr_start() {
    if (m_gap_bcr != null || m_context == null) return;
    m_gap_bcr = new BroadcastReceiver() {
      @Override
      public void onReceive(Context context, Intent intent) {
        String action = intent.getAction();
        if (!com_uti.api_result_id.equals(action)) return;
        if (m_com_api != null && m_gui_gap != null) {
          m_com_api.api_service_update(intent);
          m_gui_gap.gap_service_update(intent);
        }
      }
    };
    IntentFilter f = new IntentFilter();
    f.addAction(com_uti.api_result_id);
    f.addCategory(Intent.CATEGORY_DEFAULT);
    m_context.registerReceiver(m_gap_bcr, f);
  }

  @Override
  protected Dialog onCreateDialog(int id, Bundle args) {
    return m_gui_gap != null ? m_gui_gap.gap_dialog_create(id, args) : null;
  }

  public void gap_gui_clicked(View v) {
    if (m_gui_gap != null) m_gui_gap.gap_gui_clicked(v);
  }

  @Override
  public boolean onCreateOptionsMenu(Menu menu) {
    super.onCreateOptionsMenu(menu);
    return m_gui_gap != null && m_gui_gap.gap_menu_create(menu);
  }

  @Override
  public boolean onOptionsItemSelected(MenuItem item) {
    if (m_gui_gap != null && m_gui_gap.gap_menu_select(item.getItemId())) return true;
    return super.onOptionsItemSelected(item);
  }
}
