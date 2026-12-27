package org.ddnet.client;

import android.app.NativeActivity;
import android.content.*;
import android.content.pm.ActivityInfo;
import android.content.pm.PackageManager;
import android.media.MediaPlayer;
import android.net.Uri;
import android.provider.Settings;
import android.os.*;

import androidx.core.content.ContextCompat;

import org.libsdl.app.SDLActivity;

import java.io.File;
import java.util.Arrays;
import java.util.Locale;

public class ClientActivity extends SDLActivity {

	private static final int COMMAND_RESTART_APP = SDLActivity.COMMAND_USER + 1;

	private String[] launchArguments = new String[0];

	private final Object serverServiceMonitor = new Object();
	private Messenger serverServiceMessenger = null;
	private final ServiceConnection serverServiceConnection = new ServiceConnection() {
		@Override
		public void onServiceConnected(ComponentName name, IBinder service) {
			synchronized(serverServiceMonitor) {
				serverServiceMessenger = new Messenger(service);
			}
		}

		@Override
		public void onServiceDisconnected(ComponentName name) {
			synchronized(serverServiceMonitor) {
				serverServiceMessenger = null;
			}
		}
	};

	@Override
	protected String[] getLibraries() {
		return new String[] {
			"DDNet",
		};
	}

	@Override
	public void onCreate(Bundle savedInstanceState) {
		setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_LANDSCAPE);

		Intent intent = getIntent();
		if(intent != null) {
			String gfxBackend = intent.getStringExtra("gfx-backend");
			if(gfxBackend != null) {
				if(gfxBackend.equals("Vulkan")) {
					launchArguments = new String[] {"gfx_backend Vulkan"};
				} else if(gfxBackend.equals("GLES")) {
					launchArguments = new String[] {"gfx_backend GLES"};
				}
			}
		}

		super.onCreate(savedInstanceState);

		// ask for the music folder once at the first start
		SharedPreferences preferences = getSharedPreferences("hikclient", MODE_PRIVATE);
		if(!musicHasAccess() && !preferences.getBoolean("askedMusic", false)) {
			preferences.edit().putBoolean("askedMusic", true).apply();
			musicRequestAccess();
		}
		musicFolder();
	}

	// ----- music from the folder HIKclient, called from native code -----

	private MediaPlayer musicPlayer = null;
	private volatile boolean musicEnded = false;
	private boolean musicPausedByApp = false;
	private float musicVolumeLevel = 0.49f;

	private File musicFolder() {
		File folder = new File(Environment.getExternalStorageDirectory(), "HIKclient");
		if(musicHasAccess() && !folder.exists()) {
			folder.mkdirs();
		}
		return folder;
	}

	public boolean musicHasAccess() {
		if(Build.VERSION.SDK_INT >= 30) {
			return Environment.isExternalStorageManager();
		}
		return ContextCompat.checkSelfPermission(this, "android.permission.WRITE_EXTERNAL_STORAGE") == PackageManager.PERMISSION_GRANTED;
	}

	public void musicRequestAccess() {
		runOnUiThread(() -> {
			if(Build.VERSION.SDK_INT >= 30) {
				try {
					startActivity(new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION, Uri.parse("package:" + getPackageName())));
				} catch(ActivityNotFoundException e) {
					startActivity(new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION));
				}
			} else if(Build.VERSION.SDK_INT >= 23) {
				requestPermissions(new String[] {"android.permission.WRITE_EXTERNAL_STORAGE"}, 1209);
			}
		});
	}

	// one file name per line
	public String musicList() {
		StringBuilder result = new StringBuilder();
		File[] files = musicFolder().listFiles();
		if(files != null) {
			Arrays.sort(files);
			for(File file : files) {
				String name = file.getName().toLowerCase(Locale.ROOT);
				if(file.isFile() && name.matches(".*\\.(mp3|m4a|aac|ogg|opus|wav|flac)")) {
					result.append(file.getName()).append('\n');
				}
			}
		}
		return result.toString();
	}

	public synchronized void musicPlay(String name) {
		musicStop();
		try {
			musicPlayer = new MediaPlayer();
			musicPlayer.setDataSource(new File(musicFolder(), name).getAbsolutePath());
			musicPlayer.setOnCompletionListener(player -> musicEnded = true);
			musicPlayer.prepare();
			musicPlayer.setVolume(musicVolumeLevel, musicVolumeLevel);
			musicPlayer.start();
		} catch(Exception e) {
			// broken file, it is not skipped automatically to avoid an endless loop
			musicStop();
		}
	}

	public synchronized void musicPause(boolean paused) {
		if(musicPlayer == null) {
			return;
		}
		if(paused) {
			musicPlayer.pause();
		} else {
			musicPlayer.start();
		}
	}

	public synchronized void musicVolume(int percent) {
		// squared, so the slider feels even to the ear
		float level = percent / 100.0f;
		musicVolumeLevel = level * level;
		if(musicPlayer != null) {
			musicPlayer.setVolume(musicVolumeLevel, musicVolumeLevel);
		}
	}

	public synchronized void musicStop() {
		musicEnded = false;
		if(musicPlayer != null) {
			musicPlayer.release();
			musicPlayer = null;
		}
	}

	public boolean musicFinished() {
		return musicEnded;
	}

	@Override
	protected void onPause() {
		super.onPause();
		synchronized(this) {
			if(musicPlayer != null && musicPlayer.isPlaying()) {
				musicPlayer.pause();
				musicPausedByApp = true;
			}
		}
	}

	@Override
	protected void onResume() {
		super.onResume();
		musicFolder();
		synchronized(this) {
			if(musicPlayer != null && musicPausedByApp) {
				musicPlayer.start();
			}
			musicPausedByApp = false;
		}
	}

	@Override
	protected void onDestroy() {
		super.onDestroy();
		musicStop();
		synchronized(serverServiceMonitor) {
			if(serverServiceMessenger != null) {
				unbindService(serverServiceConnection);
			}
		}
	}

	@Override
	protected String[] getArguments() {
		return launchArguments;
	}

	@Override
	protected boolean onUnhandledMessage(int command, Object param) {
		switch(command) {
		case COMMAND_RESTART_APP:
			restartApp();
			return true;
		}
		return false;
	}

	private void restartApp() {
		Intent restartIntent =
			Intent.makeRestartActivityTask(
				getPackageManager().getLaunchIntentForPackage(
					getPackageName()
				).getComponent()
			);
		restartIntent.setPackage(getPackageName());
		startActivity(restartIntent);
	}

	// Called from native code, see android_main.cpp
	public void startServer(String[] arguments) {
		synchronized(serverServiceMonitor) {
			if(serverServiceMessenger != null) {
				return;
			}
			Intent startIntent = ServerService.createStartIntent(this, arguments);
			ContextCompat.startForegroundService(this, startIntent);
			bindService(startIntent, serverServiceConnection, 0);
		}
	}

	// Called from native code, see android_main.cpp
	public void executeCommand(String command) {
		synchronized(serverServiceMonitor) {
			if(serverServiceMessenger == null) {
				return;
			}
			try {
				serverServiceMessenger.send(ServerService.createExecuteCommandMessage(command));
			} catch (RemoteException e) {
				// Connection broken
				unbindService(serverServiceConnection);
			}
		}
	}

	// Called from native code, see android_main.cpp
	public boolean isServerRunning() {
		synchronized(serverServiceMonitor) {
			return serverServiceMessenger != null;
		}
	}
}
