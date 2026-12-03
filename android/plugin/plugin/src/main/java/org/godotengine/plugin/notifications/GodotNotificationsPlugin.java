package org.godotengine.plugin.notifications;

import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.content.Context;
import android.os.Build;

import androidx.core.app.NotificationCompat;

import org.godotengine.godot.Godot;
import org.godotengine.godot.plugin.GodotPlugin;
import org.godotengine.godot.plugin.UsedByGodot;

import java.util.Arrays;
import java.util.List;

public class GodotNotificationsPlugin extends GodotPlugin {
    private static final String DEFAULT_CHANNEL = "general";

    public GodotNotificationsPlugin(Godot godot) {
        super(godot);
    }

    @Override
    public String getPluginName() {
        return "GodotNotifications";
    }

    @Override
    public List<String> getPluginMethods() {
        return Arrays.asList(
            "isAvailable",
            "createChannel",
            "showBasicNotification"
        );
    }

    @UsedByGodot
    public boolean isAvailable() {
        return getActivity() != null;
    }

    @UsedByGodot
    public void createChannel(String channelId, String channelName, int importance) {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            Context context = getActivity();
            if (context == null) return;
            NotificationChannel channel = new NotificationChannel(
                channelId == null ? DEFAULT_CHANNEL : channelId,
                channelName == null ? "General" : channelName,
                importance
            );
            NotificationManager manager = context.getSystemService(NotificationManager.class);
            if (manager != null) manager.createNotificationChannel(channel);
        }
    }

    @UsedByGodot
    public boolean showBasicNotification(String title, String body, int notificationId, String channelId) {
        Context context = getActivity();
        if (context == null) return false;

        NotificationManager manager = (NotificationManager) context.getSystemService(Context.NOTIFICATION_SERVICE);
        if (manager == null) return false;

        String resolvedChannel = channelId == null || channelId.isEmpty() ? DEFAULT_CHANNEL : channelId;
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O &&
            manager.getNotificationChannel(resolvedChannel) == null) {
            createChannel(resolvedChannel, resolvedChannel, NotificationManager.IMPORTANCE_DEFAULT);
        }

        NotificationCompat.Builder builder = new NotificationCompat.Builder(context, resolvedChannel)
            .setSmallIcon(context.getApplicationInfo().icon)
            .setContentTitle(title == null ? "" : title)
            .setContentText(body == null ? "" : body)
            .setPriority(NotificationCompat.PRIORITY_DEFAULT)
            .setAutoCancel(true);

        manager.notify(notificationId, builder.build());
        return true;
    }
}