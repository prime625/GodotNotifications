package org.godotengine.plugin.notifications;

import android.Manifest;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.content.Context;
import android.content.pm.PackageManager;
import android.os.Build;

import androidx.core.app.NotificationCompat;

import org.godotengine.godot.Godot;
import org.godotengine.godot.plugin.GodotPlugin;
import org.godotengine.godot.plugin.UsedByGodot;

import java.util.Arrays;
import java.util.HashSet;
import java.util.Set;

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
    public Set<String> getPluginMethods() {
        return new HashSet<>(Arrays.asList(
            "isAvailable",
            "createChannel",
            "showBasicNotification"
        ));
    }

    @UsedByGodot
    public boolean isAvailable() {
        return getActivity() != null;
    }

    @UsedByGodot
    public void createChannel(String channelId, String channelName, int importance) {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.O) return;

        Context context = getActivity();
        if (context == null) return;

        String resolvedId = channelId == null || channelId.isEmpty() ? DEFAULT_CHANNEL : channelId;
        String resolvedName = channelName == null || channelName.isEmpty() ? "General" : channelName;
        NotificationChannel channel = new NotificationChannel(resolvedId, resolvedName, importance);
        NotificationManager manager = context.getSystemService(NotificationManager.class);
        if (manager != null) manager.createNotificationChannel(channel);
    }

    @UsedByGodot
    public boolean showBasicNotification(String title, String body, int notificationId, String channelId) {
        Context context = getActivity();
        if (context == null) return false;

        // Android 13+ requires the runtime notification permission.
        if (Build.VERSION.SDK_INT >= 33 &&
            context.checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED) {
            return false;
        }

        NotificationManager manager = (NotificationManager) context.getSystemService(Context.NOTIFICATION_SERVICE);
        if (manager == null) return false;

        String resolvedChannel = channelId == null || channelId.isEmpty() ? DEFAULT_CHANNEL : channelId;
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O &&
            manager.getNotificationChannel(resolvedChannel) == null) {
            createChannel(resolvedChannel, resolvedChannel, NotificationManager.IMPORTANCE_DEFAULT);
        }

        int smallIcon = context.getApplicationInfo().icon;
        if (smallIcon == 0) smallIcon = android.R.drawable.ic_dialog_info;

        NotificationCompat.Builder builder = new NotificationCompat.Builder(context, resolvedChannel)
            .setSmallIcon(smallIcon)
            .setContentTitle(title == null ? "" : title)
            .setContentText(body == null ? "" : body)
            .setPriority(NotificationCompat.PRIORITY_DEFAULT)
            .setAutoCancel(true);

        manager.notify(notificationId, builder.build());
        return true;
    }
}
