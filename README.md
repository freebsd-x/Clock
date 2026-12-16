# Clock

Alarms, timers, a stopwatch and the time in other cities, for FreeBSD-X.

- **Alarms** ring once or on the weekdays picked. The desktop keeps them
  (`~/.freebsdx/clock`) and rings, so they also ring with this app closed and on the
  lock screen, whatever Do Not Disturb says. They can't wake a computer that sleeps
  or is off: one missed that way is said afterwards.
- **Timers**: several at once, each with a name.
- **Stopwatch** with laps; it goes on while the app is closed.
- **Cities**: the system's time zones, read from `/usr/share/zoneinfo`.

Times are typed as `7:30`, `0730` or `7`; how long a timer runs as `5` (minutes),
`1:30` or `1:00:00`.

Part of **FreeBSD-X**, a GUI platform for FreeBSD. The full workspace is a
multi-repo project assembled with the [`repo`](https://gerrit.googlesource.com/git-repo)
tool:

```sh
repo init -u https://github.com/freebsd-x/manifest.git
repo sync
```

## License

Released under the MIT License — see [LICENSE](LICENSE).
