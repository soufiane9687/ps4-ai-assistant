import httpx
from typing import Optional
from config import settings


class LLMClient:
    def __init__(self):
        self.client = httpx.AsyncClient(timeout=settings.request_timeout)

    async def chat(self, message: str, system_prompt: Optional[str] = None) -> str:
        """Envía un mensaje al LLM y devuelve la respuesta."""
        provider = settings.llm_provider.lower()

        if provider == "anthropic":
            return await self._chat_anthropic(message, system_prompt)
        elif provider == "openai":
            return await self._chat_openai(message, system_prompt)
        elif provider == "ollama":
            return await self._chat_ollama(message, system_prompt)
        else:
            raise ValueError(f"Proveedor LLM no soportado: {provider}")

    async def _chat_anthropic(self, message: str, system_prompt: Optional[str]) -> str:
        if not settings.anthropic_api_key:
            raise ValueError("ANTHROPIC_API_KEY no configurada")

        headers = {
            "x-api-key": settings.anthropic_api_key,
            "anthropic-version": "2023-06-01",
            "content-type": "application/json",
        }

        messages = []
        if system_prompt:
            messages.append({"role": "system", "content": system_prompt})
        messages.append({"role": "user", "content": message})

        payload = {
            "model": settings.anthropic_model,
            "max_tokens": 2048,
            "messages": messages,
        }

        response = await self.client.post(
            "https://api.anthropic.com/v1/messages",
            headers=headers,
            json=payload,
        )
        response.raise_for_status()
        data = response.json()
        return data["content"][0]["text"]

    async def _chat_openai(self, message: str, system_prompt: Optional[str]) -> str:
        if not settings.openai_api_key:
            raise ValueError("OPENAI_API_KEY no configurada")

        headers = {
            "Authorization": f"Bearer {settings.openai_api_key}",
            "Content-Type": "application/json",
        }

        messages = []
        if system_prompt:
            messages.append({"role": "system", "content": system_prompt})
        messages.append({"role": "user", "content": message})

        payload = {
            "model": settings.openai_model,
            "messages": messages,
            "max_tokens": 2048,
        }

        response = await self.client.post(
            "https://api.openai.com/v1/chat/completions",
            headers=headers,
            json=payload,
        )
        response.raise_for_status()
        data = response.json()
        return data["choices"][0]["message"]["content"]

    async def _chat_ollama(self, message: str, system_prompt: Optional[str]) -> str:
        messages = []
        if system_prompt:
            messages.append({"role": "system", "content": system_prompt})
        messages.append({"role": "user", "content": message})

        payload = {
            "model": settings.ollama_model,
            "messages": messages,
            "stream": False,
        }

        response = await self.client.post(
            f"{settings.ollama_base_url}/api/chat",
            json=payload,
        )
        response.raise_for_status()
        data = response.json()
        return data["message"]["content"]

    async def close(self):
        await self.client.aclose()


# Instancia global
llm_client = LLMClient()