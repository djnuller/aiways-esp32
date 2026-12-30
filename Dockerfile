FROM node:22-alpine AS builder
WORKDIR /app
COPY package*.json ./
RUN npm ci --no-audit --no-fund
COPY installer ./installer
COPY firmware/firmware.bin ./firmware/firmware.bin
RUN npm run build
FROM nginx:stable-alpine
COPY nginx.conf /etc/nginx/nginx.conf
COPY --from=builder /app/dist/index.html /site/index.html
USER nginx
EXPOSE 8080
ENTRYPOINT ["nginx","-g","daemon off;"]
