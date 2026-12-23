# User's security/camera setup (context for gluqlo intruder alerts)
- Motion (upstream motion-project daemon, NOT forked on GitHub) runs on the clock box;
  only its config is on GitHub: tire-regroover/motion_config (motion.conf, motion_trig,
  lighttpd.conf). Repo is OUT OF DATE vs the live box — user wires the SIGUSR1/USR2
  signals himself. NEVER push/update motion_config (user order 2026-12-23); read-only OK.
- motion_trig: bash hook for motion events (email via msmtp/uuenview on picture/movie;
  on_motion_detected has a commented nc to 192.168.0.19). motion.conf: 1920x1080@60,
  /dev/video0, target /cam_local, hooks call motion_trig.
- Web front-end: tire-regroover/casey_www ("cam front-end": casey_scripts start_cam/
  stop_cam/take_movie/take_pic + html). Also vibeclockweb repo exists.
- Gluqlo alerts are the visual deterrent: USR1 red 3min -> yellow 3min -> schedule;
  USR2 yellow 3min. Real alarm sounds are the user's own buzzers/Arduinos, never the app.