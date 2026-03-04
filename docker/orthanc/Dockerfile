FROM orthanc/orthanc:latest

# Copy Orthanc configuration
COPY orthanc.json /etc/orthanc/

# Create directories for storage
RUN mkdir -p /var/lib/orthanc/db /var/lib/orthanc/images

# Set permissions
RUN chown -R orthanc:orthanc /var/lib/orthanc /etc/orthanc

# Expose DICOM and HTTP ports
EXPOSE 4242 8042

# Start Orthanc
CMD ["/usr/sbin/orthanc", "/etc/orthanc/orthanc.json"]
