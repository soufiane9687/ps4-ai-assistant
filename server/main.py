from fastapi import FastAPI, HTTPException
from fastapi.middleware.cors import CORSMiddleware
from pydantic import BaseModel
from llm_client import llm_client
import logging

logging.basicConfig(level=logging.INFO)
logger = logging.getLogger(__name__)

app = FastAPI(title="PS4 AI Assistant Backend")

# CORS para permitir peticiones desde la PS4 en la red local
app.add_middleware(
    CORSMiddleware,
    allow_origins=["*"],
    allow_credentials=True,
    allow_methods=["*"],
    allow_headers=["*"],
)


class ChatRequest(BaseModel):
    message: str
    system_prompt: str | None = None


class ChatResponse(BaseModel):
    response: str


class HealthResponse(BaseModel):
    status: str
    llm_provider: str


@app.get("/health", response_model=HealthResponse)
async def health_check():
    from config import settings
    return HealthResponse(
        status="ok",
        llm_provider=settings.llm_provider,
    )


@app.post("/chat", response_model=ChatResponse)
async def chat_endpoint(request: ChatRequest):
    """Endpoint principal para el chat con la IA."""
    logger.info(f"Recibido mensaje: {request.message[:50]}...")

    try:
        response = await llm_client.chat(
            message=request.message,
            system_prompt=request.system_prompt,
        )
        return ChatResponse(response=response)
    except httpx.HTTPStatusError as e:
        logger.error(f"Error HTTP del proveedor LLM: {e.response.status_code} - {e.response.text}")
        raise HTTPException(status_code=502, detail=f"Error del proveedor LLM: {e.response.status_code}")
    except Exception as e:
        logger.error(f"Error procesando chat: {e}")
        raise HTTPException(status_code=500, detail=f"Error interno: {str(e)}")


@app.on_event("shutdown")
async def shutdown_event():
    await llm_client.close()


if __name__ == "__main__":
    import uvicorn
    from config import settings
    uvicorn.run(app, host=settings.host, port=settings.port)