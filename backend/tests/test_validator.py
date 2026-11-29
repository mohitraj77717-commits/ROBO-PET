import pytest
from backend.validator import validator

def test_valid_emotions():
    emotions = ["happy", "sad", "angry", "sleepy", "neutral", "surprised", "confused"]
    for emo in emotions:
        assert validator.validate_emotion(emo) == emo

def test_invalid_emotion_defaults_to_neutral():
    assert validator.validate_emotion("ecstatic") == "neutral"
    assert validator.validate_emotion("") == "neutral"
    assert validator.validate_emotion(None) == "neutral"
    assert validator.validate_emotion("malicious_code_injection") == "neutral"

def test_valid_movements():
    valid_moves = ["dance", "nod", "shake", "look", "wave", "wiggle"]
    for move in valid_moves:
        assert validator.validate_action(move) == move

    # Directional aliases normalize to "look"
    assert validator.validate_action("look_left") == "look"
    assert validator.validate_action("look_right") == "look"
    assert validator.validate_action("look_center") == "look"

def test_invalid_movement_returns_none():
    assert validator.validate_action("fly") is None
    assert validator.validate_action("destroy_world") is None
    assert validator.validate_action("") is None
    assert validator.validate_action(None) is None

def test_valid_display_features():
    # Exactly four features: show_date, show_time, show_temperature, show_timer
    valid_displays = ["show_date", "show_time", "show_temperature", "show_timer"]
    for disp in valid_displays:
        assert validator.validate_display(disp) == disp

    # Aliases
    assert validator.validate_display("date") == "show_date"
    assert validator.validate_display("time") == "show_time"
    assert validator.validate_display("temperature") == "show_temperature"
    assert validator.validate_display("temp") == "show_temperature"
    assert validator.validate_display("timer") == "show_timer"

def test_obsolete_commands_rejected():
    # Obsolete display and utility commands must return None or False
    obsolete_cmds = ["show_datetime", "status", "reset_expression", "show_battery"]
    for cmd in obsolete_cmds:
        assert validator.validate_display(cmd) is None
        is_valid, _, _ = validator.validate_manual_command(cmd)
        assert is_valid is False

def test_manual_command_validation():
    # Valid movement
    is_valid, cat, meta = validator.validate_manual_command("dance", "movements")
    assert is_valid is True
    assert cat == "movements"

    # Valid movement without category specified
    is_valid, cat, meta = validator.validate_manual_command("wave")
    assert is_valid is True
    assert cat == "movements"

    # Valid emotion
    is_valid, cat, meta = validator.validate_manual_command("happy", "emotions")
    assert is_valid is True
    assert cat == "emotions"

    # Valid display features
    for disp in ["show_date", "show_time", "show_temperature", "show_timer"]:
        is_valid, cat, meta = validator.validate_manual_command(disp, "display")
        assert is_valid is True
        assert cat == "display"

    # Invalid command
    is_valid, cat, meta = validator.validate_manual_command("hack_system")
    assert is_valid is False

def test_sanitize_ai_output():
    raw_ai = {
        "response": "Hello world! I am excited to meet you.",
        "emotion": "happy",
        "action": "dance",
        "display_action": "show_time",
        "metadata": {"test": 123}
    }
    sanitized = validator.sanitize_ai_output(raw_ai)
    assert sanitized["response"] == "Hello world! I am excited to meet you."
    assert sanitized["emotion"] == "happy"
    assert sanitized["action"] == "dance"
    assert sanitized["display_action"] == "show_time"
    assert sanitized["metadata"] == {"test": 123}

def test_sanitize_malformed_ai_output():
    sanitized = validator.sanitize_ai_output("not a dict")
    assert sanitized["emotion"] == "neutral"
    assert sanitized["action"] is None
    assert sanitized["display_action"] is None
    assert isinstance(sanitized["response"], str)
