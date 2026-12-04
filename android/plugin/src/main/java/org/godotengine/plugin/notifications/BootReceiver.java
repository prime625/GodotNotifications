package org.godotengine.plugin.notifications;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import org.json.JSONObject;
import java.util.Iterator;

public final class BootReceiver extends BroadcastReceiver {
    @Override public void onReceive(Context context, Intent intent) {
        JSONObject all = GodotNotificationsPlugin.readItems(context);
        Iterator<String> ids = all.keys();
        while (ids.hasNext()) {
            String id = ids.next();
            JSONObject item = all.optJSONObject(id);
            if (item == null) continue;
            long timestamp = item.optLong("timestamp", 0L) * 1000L;
            String repeat = item.optString("repeat", "none");
            if (timestamp > System.currentTimeMillis()) {
                GodotNotificationsPlugin.setAlarm(context, id, item, timestamp);
            } else if ("daily".equals(repeat) || "weekly".equals(repeat)) {
                long interval = "daily".equals(repeat) ? 86400000L : 604800000L;
                GodotNotificationsPlugin.setAlarm(context, id, item, System.currentTimeMillis() + interval);
            }
        }
    }
}