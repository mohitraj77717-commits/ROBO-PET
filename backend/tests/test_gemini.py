import pytest
from backend.gemini_service import gemini_service

def test_fallback_greeting():
    res = gemini_service.generate_chat_response("Hello ROBO PET!")
    assert isinstance(res["response"], str)
    assert len(res["response"]) > 0
    assert res["emotion"] in ("happy", "neutral")
    assert res["action"] in ("wave", "nod", "wiggle", "look", None)

def test_fallback_dance():
    res = gemini_service.generate_chat_response("Can you dance for me?")
    assert res["action"] == "dance"
    assert res["emotion"] == "happy"

def test_fallback_joke():
    res = gemini_service.generate_chat_response("Tell me a funny joke")
    assert isinstance(res["response"], str)
    assert len(res["response"]) > 10

def test_fallback_look():
    res = gemini_service.generate_chat_response("Can you look around?")
    assert res["action"] == "look"
    assert res["emotion"] == "neutral"

def test_fallback_display_time():
    res = gemini_service.generate_chat_response("What is the time right now?")
    assert res["display_action"] == "show_time"
    assert res["emotion"] == "neutral"
    assert res["action"] == "nod"

def test_fallback_display_date():
    res = gemini_service.generate_chat_response("What is today's date?")
    assert res["display_action"] == "show_date"
    assert res["emotion"] == "neutral"

def test_fallback_display_temperature():
    res = gemini_service.generate_chat_response("What is the temperature outside?")
    assert res["display_action"] == "show_temperature"
    assert res["emotion"] == "neutral"

def test_fallback_display_timer():
    res = gemini_service.generate_chat_response("Start a timer for 10 seconds")
    assert res["display_action"] == "show_timer"

def test_chat_history_recording():
    gemini_service.clear_history()
    gemini_service.generate_chat_response("Hi there!")
    assert len(gemini_service.chat_history) == 2
    assert gemini_service.chat_history[0]["role"] == "user"
    assert gemini_service.chat_history[1]["role"] == "assistant"
    gemini_service.clear_history()
