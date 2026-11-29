# backend/temperature_service.py — Real Temperature Service Provider

import json
import logging
import time
import urllib.request
from typing import Tuple, Optional

logger = logging.getLogger("RoboPet.TemperatureService")

class TemperatureService:
    def __init__(self):
        self._cached_temp: Optional[float] = None
        self._cached_desc: Optional[str] = None
        self._cache_timestamp: float = 0.0
        self._cache_ttl_sec: float = 300.0  # 5 minutes cache

    def get_real_temperature(self) -> Tuple[Optional[float], Optional[str]]:
        """
        Retrieves real measured ambient temperature from a real weather service.
        Returns: (temp_celsius, description) or (None, None) if unreachable.
        Does NOT generate fake, random, or hardcoded dummy values.
        """
        now = time.time()
        if self._cached_temp is not None and (now - self._cache_timestamp) < self._cache_ttl_sec:
            return self._cached_temp, self._cached_desc

        # Source 1: wttr.in format=j1 (real meteorological observation)
        try:
            req = urllib.request.Request(
                "https://wttr.in/?format=j1",
                headers={"User-Agent": "ROBO-PET/1.0"}
            )
            with urllib.request.urlopen(req, timeout=4.0) as resp:
                data = json.loads(resp.read().decode("utf-8"))
                current = data["current_condition"][0]
                temp_c = float(current["temp_C"])
                desc = current["weatherDesc"][0]["value"]
                self._cached_temp = temp_c
                self._cached_desc = desc
                self._cache_timestamp = now
                logger.info(f"Retrieved real temperature from wttr.in: {temp_c}°C ({desc})")
                return temp_c, desc
        except Exception as e:
            logger.warning(f"Live temperature fetch from wttr.in failed: {e}")

        # Source 2: Open-Meteo public API fallback
        try:
            req = urllib.request.Request(
                "https://api.open-meteo.com/v1/forecast?latitude=28.6139&longitude=77.2090&current_weather=true",
                headers={"User-Agent": "ROBO-PET/1.0"}
            )
            with urllib.request.urlopen(req, timeout=4.0) as resp:
                data = json.loads(resp.read().decode("utf-8"))
                current = data.get("current_weather", {})
                if "temperature" in current:
                    temp_c = float(current["temperature"])
                    desc = "Real Weather"
                    self._cached_temp = temp_c
                    self._cached_desc = desc
                    self._cache_timestamp = now
                    logger.info(f"Retrieved real temperature from Open-Meteo: {temp_c}°C")
                    return temp_c, desc
        except Exception as e:
            logger.warning(f"Live temperature fetch from Open-Meteo failed: {e}")

        # If previous valid cache exists, return it
        if self._cached_temp is not None:
            return self._cached_temp, self._cached_desc

        return None, None

    def get_temperature_display_strings(self) -> Tuple[str, str]:
        """
        Helper returning formatted temperature and description strings for OLED display.
        """
        temp_c, desc = self.get_real_temperature()
        if temp_c is not None:
            return f"{temp_c:.1f} C", desc or ""
        return "N/A", "Sensor Offline"

# Global singleton
temperature_service = TemperatureService()
