"""Use a private portal to select real copied game/race files; no game-state injection."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import dbus
import dbus.service
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib

parser = argparse.ArgumentParser()
parser.add_argument('--client', required=True)
args = parser.parse_args()
assert os.environ.get('STARS_TEST_PRIVATE_BUS') == '1'
DBusGMainLoop(set_as_default=True)
bus = dbus.SessionBus()
name = dbus.service.BusName('org.freedesktop.portal.Desktop', bus)
loop = GLib.MainLoop()
requests = []
calls = []

class Request(dbus.service.Object):
    @dbus.service.signal('org.freedesktop.portal.Request', signature='ua{sv}')
    def Response(self, status, result): pass
    @dbus.service.method('org.freedesktop.portal.Request')
    def Close(self): pass

class Chooser(dbus.service.Object):
    def choose(self, parent, title, options, sender, save):
        assert len(calls) < len(steps), (title, calls)
        step, expected_save, selection, suggested_name = steps[len(calls)]
        assert save == expected_save, (step, title)
        assert options['modal'] and options.get('filters'), (step, options)
        assert parent == '' or str(parent).startswith(('x11:', 'wayland:')), (step, parent)
        if suggested_name is not None:
            assert options['current_name'] == suggested_name, (step, options['current_name'])
        calls.append(step)
        path = '/org/freedesktop/portal/desktop/request/' + str(sender)[1:].replace('.', '_') + '/' + str(options['handle_token'])
        request = Request(bus, path)
        requests.append(request)
        def respond():
            result = {} if selection is None else {'uris': dbus.Array([selection.as_uri()], signature='s')}
            request.Response(dbus.UInt32(1 if selection is None else 0), dbus.Dictionary(result, signature='sv'))
            return False
        GLib.timeout_add(60, respond)
        return dbus.ObjectPath(path)
    @dbus.service.method('org.freedesktop.portal.FileChooser', in_signature='ssa{sv}', out_signature='o', sender_keyword='sender')
    def OpenFile(self, parent, title, options, sender): return self.choose(parent, title, options, sender, False)
    @dbus.service.method('org.freedesktop.portal.FileChooser', in_signature='ssa{sv}', out_signature='o', sender_keyword='sender')
    def SaveFile(self, parent, title, options, sender): return self.choose(parent, title, options, sender, True)

with tempfile.TemporaryDirectory(prefix='stars-file-workflow-') as directory:
    root = Path(directory) / 'étoiles-Ω'
    root.mkdir()
    fixture = Path(__file__).resolve().parents[1] / 'scaffold/fixtures/regression/native/oneai1/checkpoints/000'
    for suffix in ('.m1', '.xy', '.hst'):
        shutil.copyfile(fixture / ('game' + suffix), root / ('café-Ω' + suffix))
    game, race = root / 'café-Ω.m1', root / 'race-long-ΩΩΩΩ-native-filename.r1'
    race_repeat = root / 'race-repeat-é-Ω.r1'
    race_export = root / 'Exports' / 'Managed.r1'
    race_export.parent.mkdir()
    managed = root / 'Games' / 'Renamed copy'
    managed.mkdir(parents=True)
    for suffix in ('.m1', '.xy', '.hst'):
        shutil.copyfile(fixture / ('game' + suffix), managed / ('Renamed copy' + suffix))
    (managed / '.library').write_text('2\nRenamed copy\n0\n0\ncafé-Ω\n', encoding='utf-8')
    game = managed / 'Renamed copy.m1'
    export_choice = root / 'user-orders.changed-extension'
    exported = root / 'user-orders.x1'
    previous_export = root / 'previous-orders.x1'
    previous_export.write_bytes(b'previous exported orders')
    shutil.copyfile(previous_export, exported)
    assert not export_choice.exists()
    managed_orders = managed / 'Renamed copy.x1'
    managed_turn = managed / 'Renamed copy.m1'
    export_failure = root / 'missing-directory' / 'cannot-write.x1'
    steps = [
        ('typed open', False, game, None),
        ('typed open cancelled', False, None, None),
        ('open game cancelled', False, None, None),
        ('open managed game', False, game, None),
        ('save race cancelled', True, None, None),
        ('save race', True, race, None),
        ('open saved race', False, race, None),
        ('save race with full filename suggestion', True, race_repeat, race.name),
        ('export managed race', True, race_export, race_export.name),
        ('import selected race', False, race_repeat, None),
        ('export orders cancelled', True, None, 'café-Ω.x1'),
        ('export orders replacement declined', True, export_choice, 'café-Ω.x1'),
        ('export orders replacement confirmed', True, export_choice, 'café-Ω.x1'),
    ]
    chooser = Chooser(bus, '/org/freedesktop/portal/desktop')
    env = dict(os.environ, STARS_SETTINGS_DIR=str(root), STARS_PROFILE_DIR=str(root), STARS_TEST_GAME_PATH=str(game),
               STARS_TEST_RACE_PATH=str(race), STARS_TEST_RACE_REPEAT_PATH=str(race_repeat),
               STARS_TEST_RACE_EXPORT_PATH=str(race_export),
               STARS_TEST_EXPORT_EXPECTED=str(exported), STARS_TEST_EXPORT_PREVIOUS=str(previous_export),
               STARS_TEST_MANAGED_ORDERS=str(managed_orders),
               STARS_TEST_MANAGED_TURN=str(managed_turn), STARS_TEST_EXPORT_FAILURE_TARGET=str(export_failure),
               STARS_FILE_DIALOG_BACKEND='portal', SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy', STARS_SDL_RENDERER='software')
    env.pop('STARS_LIBRARY_DIR', None)
    client = subprocess.Popen([str(Path(args.client).resolve())], cwd=root, env=env)
    def poll():
        if client.poll() is None: return True
        loop.quit()
        return False
    def timeout():
        client.kill(); loop.quit(); return False
    GLib.timeout_add(30, poll)
    GLib.timeout_add_seconds(45, timeout)
    loop.run()
    assert client.wait() == 0, calls
    assert calls == [step[0] for step in steps], calls
    # The client compares the files immediately after export. The later failed
    # export saves again, including a fresh BOF salt in the managed copy.
    assert exported.is_file() and managed_orders.is_file()
    assert exported.read_bytes() != previous_export.read_bytes()
    assert (managed / 'Renamed copy.m1').is_file()
    assert race.is_file() and race.stat().st_size > 0
    assert race_repeat.is_file() and race_repeat.stat().st_size > 0
print('Native portal game open, race save/import/export, and orders export passed on UTF-8 paths')
