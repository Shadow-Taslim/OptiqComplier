FROM debian:bookworm-slim AS cpp-build
RUN apt-get update \
    && apt-get install -y --no-install-recommends flex bison cmake g++ make \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY compiler ./compiler
RUN cmake -S compiler/cpp-frontend -B build/cpp-frontend -DOPTIQ_CPP_BUILD_TESTS=OFF \
    && cmake --build build/cpp-frontend --parallel

FROM node:22-bookworm-slim AS frontend-build
WORKDIR /app
COPY frontend/package.json frontend/package-lock.json ./frontend/
RUN cd frontend && npm ci
COPY frontend ./frontend
COPY examples ./examples
RUN cd frontend && npm run build

FROM node:22-bookworm-slim AS server-deps
WORKDIR /app
COPY server/package.json server/package-lock.json ./server/
RUN cd server && npm ci --omit=dev

FROM node:22-bookworm-slim
ENV NODE_ENV=production \
    PORT=3001
WORKDIR /app
COPY --from=server-deps /app/server/node_modules ./server/node_modules
COPY server ./server
COPY --from=cpp-build /src/build/cpp-frontend ./build/cpp-frontend
COPY --from=frontend-build /app/frontend/dist ./frontend/dist
EXPOSE 3001
CMD ["node", "server/index.js"]
